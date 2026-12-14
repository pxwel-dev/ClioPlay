#!/usr/bin/env python3
"""End-to-end test for Flag-Preserving CH, QAD7 avoid flags, CH Plateau
alternatives, Soft-Avoid fallback, Legacy CPR2 cls==1 fallback, and
Automatic Route Preview UI flows."""
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / 'navigation-builder' / 'tools'
sys.path.insert(0, str(TOOLS))


def make_four_corridor_ways():
    def way(wid, nodes, pts, **tags):
        return {
            'type': 'Feature',
            'properties': {'@id': wid, '@way_nodes': nodes, **tags},
            'geometry': {'type': 'LineString', 'coordinates': pts},
        }

    # Endpoints: S -> J1 (west approach), J2 -> D (east approach), D -> I (ferry-only island)
    S = (-1.700, 54.980)
    J1 = (-1.690, 54.980)
    J2 = (-1.610, 54.980)
    D = (-1.600, 54.980)
    I = (-1.600, 54.950)
    I2 = (-1.600, 54.935)

    # Corridor 1 (North Motorway - fastest, ~70 mph)
    M1a = (-1.670, 54.990)
    M1b = (-1.650, 54.990)
    M1c = (-1.630, 54.990)

    # Corridor 2 (Mid-North Toll Primary - 2nd fastest, ~50 mph, within plateau window of Corridor 1)
    M2a = (-1.670, 54.985)
    M2b = (-1.650, 54.985)
    M2c = (-1.630, 54.985)

    # Corridor 3 (Mid-South Ferry - 3rd fastest: secondary approaches + short ferry crossing)
    M3a = (-1.670, 54.975)
    M3b = (-1.655, 54.975)
    M3c = (-1.645, 54.975)
    M3d = (-1.630, 54.975)

    # Corridor 4 (Far South Free Secondary - 4th fastest, clean free road)
    M4a = (-1.670, 54.950)
    M4b = (-1.650, 54.950)
    M4c = (-1.630, 54.950)

    return [
        way(100, [1, 2], [S, J1], highway='primary', name='West Approach', maxspeed='50 mph'),
        way(101, [3, 4], [J2, D], highway='primary', name='East Approach', maxspeed='50 mph'),
        # Corridor 1: Motorway (split into 2 ways so M1b is a topology vertex)
        way(201, [2, 10, 11], [J1, M1a, M1b], highway='motorway', name='M1 North', maxspeed='70 mph', oneway='no'),
        way(202, [11, 12, 3], [M1b, M1c, J2], highway='motorway', name='M1 North', maxspeed='70 mph', oneway='no'),
        # Corridor 2: Toll Primary (split into 2 ways so M2b is a topology vertex)
        way(301, [2, 20, 21], [J1, M2a, M2b], highway='primary', name='Toll Bridge W', maxspeed='50 mph', toll='yes'),
        way(302, [21, 22, 3], [M2b, M2c, J2], highway='primary', name='Toll Bridge E', maxspeed='50 mph', toll='yes'),
        # Corridor 3: Ferry crossing (secondary approaches + short ferry link)
        way(401, [2, 30, 31], [J1, M3a, M3b], highway='secondary', name='Ferry Rd W', maxspeed='40 mph'),
        way(402, [31, 32], [M3b, M3c], route='ferry', name='Tyne Ferry'),
        way(403, [32, 33, 3], [M3c, M3d, J2], highway='secondary', name='Ferry Rd E', maxspeed='40 mph'),
        # Corridor 4: Free Secondary (longer south loop so slower than Ferry)
        way(501, [2, 40, 41], [J1, M4a, M4b], highway='secondary', name='South Free W', maxspeed='40 mph'),
        way(502, [41, 42, 3], [M4b, M4c, J2], highway='secondary', name='South Free E', maxspeed='40 mph'),
        # Island Ferry + Island Road (only route from mainland to Island Town -> tests Soft-Avoid Fallback!)
        way(601, [4, 50], [D, I], route='ferry', name='Island Ferry'),
        way(602, [50, 51], [I, I2], highway='secondary', name='Island Road', maxspeed='40 mph'),
    ]


class RouteAlternativesTests(unittest.TestCase):
    def test_flag_preserving_ch_and_preview_end_to_end(self):
        if not shutil.which('c++') or not shutil.which('cc'):
            self.skipTest('host C/C++ compiler required')
        import build_route
        from native_helper import ensure_compiled

        with tempfile.TemporaryDirectory(prefix='clioplay-alt-') as td:
            work = Path(td)
            cpr = work / 'route.cpr'
            qad = work / 'route.qad'
            legacy_cpr = work / 'legacy.cpr'
            db = build_route.open_db(work / 'route4.sqlite')
            try:
                ways = make_four_corridor_ways()
                build_route.observe_pass(iter(ways), db, None)
                build_route.mark_restriction_vias(db, [])
                nphys, raw_nodes = build_route.build_topology_map(db)
                geom = work / 'cpr2.geom'
                stats2 = build_route.compression_pass(iter(ways), db, geom, None)
                nstate, _ = build_route.resolve_turn_restrictions(db, [], nphys)
                info = build_route.pack(
                    db, cpr, work, geom, nphys, nstate, raw_nodes,
                    stats2['geometry_points'], 4000, 6.0, None
                )
                self.assertGreater(info['ch_arcs'], 0)
            finally:
                db.close()

            # Build matching QAD7 file with the real native build_qadj tool.
            qadj_bin = ensure_compiled(
                'build_qadj', TOOLS / 'build_qadj.cpp',
                ['-O3', '-std=c++17', '-DNDEBUG'], fallback_dir=work
            )
            subprocess.run([str(qadj_bin), str(cpr), str(qad)], check=True)

            # Create a legacy v3.0.2 copy of route.cpr by clearing HDR_FLAG_AVOID (bit 2 of hdr.flags at offset 6).
            raw = bytearray(cpr.read_bytes())
            flags = struct.unpack_from('<H', raw, 6)[0]
            self.assertTrue(flags & 4, 'CPR2 header must set HDR_FLAG_AVOID')
            struct.pack_into('<H', raw, 6, flags & ~4)
            legacy_cpr.write_bytes(raw)

            # The selected engine must preserve existing route/avoid semantics.
            for mode in ("active",):
                paired = True
                host_root = work / ("host-" + mode)
                (host_root / 'clio843').mkdir(parents=True)
                exe = host_root / 'route-alternatives'
                subprocess.run([
                    'cc', '-O0' if paired else '-O1', '-g', '-fsanitize=undefined', '-fno-sanitize-recover=all',
                    f'-DCLIO_HOST_ROOT="{host_root}/"',
                    str(ROOT / 'tests' / 'route-alternatives.c'),
                    '-lm', '-o', str(exe)
                ], check=True)
                res = subprocess.run(
                    [str(exe), str(cpr), str(qad), str(legacy_cpr)],
                    capture_output=True, text=True
                )
                if res.returncode != 0:
                    self.fail(f'route-alternatives (mode={mode}) exited {res.returncode}\nSTDOUT:\n{res.stdout}\nSTDERR:\n{res.stderr}')
                self.assertIn('CH Plateau extracted', res.stdout)
                if paired:self.assertIn('Real CH point alternatives:',res.stdout)
                self.assertIn('Avoid Motorways (QAD7)', res.stdout)
                self.assertIn('Avoid All 3 (QAD7)', res.stdout)
                self.assertIn('Soft-Avoid Fallback', res.stdout)
                self.assertIn('Legacy v3.0.2 map Avoid Motorways fallback verified', res.stdout)

    def test_long_ferry_segment_subdivided_for_qad7(self):
        """A single >65.5 km open-water ferry segment must subdivide in CPR2 so QAD7 builds cleanly."""
        if not shutil.which('c++'):
            self.skipTest('host C++ compiler required')
        import build_route
        from inspect_route import CPR2
        from native_helper import ensure_compiled

        ways = [{
            'type': 'Feature',
            'properties': {
                '@id': 9001, '@way_nodes': [1, 2],
                'route': 'ferry', 'motor_vehicle': 'yes', 'name': 'Cross-Channel Ferry',
            },
            'geometry': {
                'type': 'LineString',
                # ~298 km single straight segment (> 4x QAD7 uint16 65,535 m limit)
                'coordinates': [(-2.0, 50.0), (2.0, 50.8)],
            },
        }]
        with tempfile.TemporaryDirectory(prefix='clioplay-long-ferry-') as td:
            work = Path(td)
            cpr = work / 'route.cpr'
            qad = work / 'route.qadj'
            db = build_route.open_db(work / 'route.sqlite')
            try:
                build_route.observe_pass(iter(ways), db, None)
                build_route.mark_restriction_vias(db, [])
                nphys, raw_nodes = build_route.build_topology_map(db)
                geom = work / 'cpr2.geom'
                stats2 = build_route.compression_pass(iter(ways), db, geom, None)
                nstate, _ = build_route.resolve_turn_restrictions(db, [], nphys)
                info = build_route.pack(
                    db, cpr, work, geom, nphys, nstate, raw_nodes,
                    stats2['geometry_points'], 4000, 6.0, None
                )
                self.assertGreater(info['geometry_points'], 2)
            finally:
                db.close()

            r = CPR2(cpr)
            try:
                pts = r.geom_base(0)
            finally:
                r.f.close()
            self.assertEqual(pts[0], (5000000, -200000))
            self.assertEqual(pts[-1], (5080000, 200000))
            for (la0, lo0), (la1, lo1) in zip(pts, pts[1:]):
                self.assertLessEqual(max(abs(la1 - la0), abs(lo1 - lo0)), build_route.MAX_GEOM_STEP_E5 + 1)

            qadj_bin = ensure_compiled(
                'build_qadj', TOOLS / 'build_qadj.cpp',
                ['-O3', '-std=c++17', '-DNDEBUG'], fallback_dir=work
            )
            subprocess.run([str(qadj_bin), str(cpr), str(qad)], check=True)
            self.assertTrue(qad.is_file() and qad.stat().st_size > 80)


if __name__ == '__main__':
    unittest.main()
