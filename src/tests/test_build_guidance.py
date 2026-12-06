#!/usr/bin/env python3
"""Unit test for build_guidance.py + CPG1 binary parsing."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'navigation-builder' / 'tools'))
import build_guidance as bg


class TestBuildGuidance(unittest.TestCase):
    def test_parsers(self):
        self.assertEqual(
            bg.parse_turn_lanes('left|through|through;slight_right|right'),
            [bg.LANE_LEFT, bg.LANE_THRU, bg.LANE_THRU | bg.LANE_SRIGHT, bg.LANE_RIGHT],
        )
        self.assertEqual(bg.parse_turn_lanes('through|through'), [])
        self.assertEqual(bg.parse_turn_lanes('single'), [])
        self.assertEqual(bg.parse_symbols('airport;services'), bg.SYM_AIRPORT | bg.SYM_SERVICES)
        self.assertEqual(bg.clean_sign_text('Manchester;Salford;Bolton', 40), 'Manchester / Salford')

    def test_pack(self):
        with tempfile.TemporaryDirectory() as td:
            out = Path(td) / 'guidance.cpg'
            rep = bg.pack_guidance(out, 256, 1024, {
                12: {'lanes': [bg.LANE_LEFT, bg.LANE_THRU, bg.LANE_THRU, bg.LANE_SRIGHT | bg.LANE_RIGHT], 'tier': bg.TIER_MOTORWAY},
                13: {'tier': bg.TIER_MOTORWAY, 'symbols': bg.SYM_AIRPORT, 'exit_ref': 'J12', 'shield_ref': 'M60', 'dest': 'Manchester;Salford'},
            })
            self.assertEqual(rep['records'], 2)
            self.assertEqual(rep['lane_records'], 1)
            self.assertEqual(rep['signboard_records'], 1)
            self.assertEqual(out.stat().st_size, rep['bytes'])
            self.assertEqual(out.read_bytes()[:4], b'CPG1')

    def test_read_route_way_table_matches_cpr2_v5(self):
        """read_route_way_table must match build_route.BASE (24 B) and decode forward/backward arcs."""
        import shutil
        if not shutil.which('c++'):
            self.skipTest('host C++ compiler required')
        import build_route

        self.assertEqual(bg.CPR_HDR.size, build_route.HDR.size)
        self.assertEqual(bg.CPR_BASE.size, build_route.BASE.size)

        ways = [
            {
                'type': 'Feature',
                'properties': {
                    '@id': 501, '@way_nodes': [1, 2, 3],
                    'highway': 'primary', 'oneway': 'no', 'name': 'A1', 'maxspeed': '50 mph',
                },
                'geometry': {'type': 'LineString', 'coordinates': [(-1.60, 54.98), (-1.59, 54.98), (-1.58, 54.98)]},
            },
            {
                'type': 'Feature',
                'properties': {
                    '@id': 502, '@way_nodes': [3, 4],
                    'highway': 'motorway_link', 'oneway': 'yes', 'maxspeed': '50 mph',
                },
                'geometry': {'type': 'LineString', 'coordinates': [(-1.58, 54.98), (-1.57, 54.99)]},
            },
        ]
        with tempfile.TemporaryDirectory() as td:
            work = Path(td)
            cpr = work / 'route.cpr'
            db = build_route.open_db(work / 'r.sqlite')
            try:
                build_route.observe_pass(iter(ways), db, None)
                build_route.mark_restriction_vias(db, [])
                nphys, raw_nodes = build_route.build_topology_map(db)
                geom = work / 'r.geom'
                stats2 = build_route.compression_pass(iter(ways), db, geom, None)
                nstate, _ = build_route.resolve_turn_restrictions(db, [], nphys)
                build_route.pack(db, cpr, work, geom, nphys, nstate, raw_nodes, stats2['geometry_points'], 4000, 6.0, None)
            finally:
                db.close()

            base_edges, geom_points, cls_arr, rev_arr, way_ids = bg.read_route_way_table(cpr)
            self.assertEqual(base_edges, 3)  # 2 directed arcs for two-way 501 + 1 for oneway 502
            self.assertEqual(geom_points, 5)
            by_way = {}
            for aid in range(base_edges):
                by_way.setdefault(way_ids[aid], []).append((cls_arr[aid], rev_arr[aid]))
            self.assertEqual(sorted(by_way[501]), [(3, 0), (3, 1)])
            self.assertEqual(by_way[502], [(1, 0)])


if __name__ == '__main__':
    unittest.main()
