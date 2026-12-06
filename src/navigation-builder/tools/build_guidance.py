#!/usr/bin/env python3
"""Build opt-in OEM Highway Signboard & Lane Guidance sidecar (guidance.cpg / CPG1).

Reads an existing CPR2 v5 route.cpr (using its lossless trailing u64 OSM way_ids)
and the source .osm.pbf extract to emit a compact sorted binary sidecar keyed by
physical base arc ID. Zero changes to existing maps when omitted.
"""
from __future__ import annotations

import argparse
from pathlib import Path
import struct
import sys

CPG_MAGIC = b'CPG1'
CPG_VER = 1
CPG_HDR = struct.Struct('<4sHHIIIII')   # 28 bytes
CPG_IDX = struct.Struct('<II')          # 8 bytes: phys_arc, rec_off

CPR_HDR = struct.Struct('<4sHH11I10I4i')
CPR_BASE = struct.Struct('<IIIIHHBBB3x')

FLAG_HAS_LANES = 1
FLAG_HAS_SIGN = 2
TIER_MOTORWAY = 0
TIER_PRIMARY = 1
TIER_URBAN = 2

SYM_AIRPORT = 1
SYM_FERRY = 2
SYM_SERVICES = 4
SYM_MOTORWAY = 8

LANE_LEFT = 1
LANE_SLEFT = 2
LANE_THRU = 4
LANE_SRIGHT = 8
LANE_RIGHT = 16
LANE_UTURN = 32

_TURN_MAP = {
    'left': LANE_LEFT,
    'sharp_left': LANE_LEFT,
    'slight_left': LANE_SLEFT,
    'merge_to_left': LANE_SLEFT,
    'through': LANE_THRU,
    'none': LANE_THRU,
    '': LANE_THRU,
    'slight_right': LANE_SRIGHT,
    'merge_to_right': LANE_SRIGHT,
    'right': LANE_RIGHT,
    'sharp_right': LANE_RIGHT,
    'reverse': LANE_UTURN,
}


def parse_turn_lanes(raw: str) -> list[int]:
    """Parse OSM turn:lanes string (e.g. 'left|through|through;slight_right|right') into <=8 masks."""
    if not raw or '|' not in raw:
        return []
    parts = raw.split('|')
    if len(parts) < 2 or len(parts) > 8:
        return []
    out = []
    any_non_thru = False
    for lane in parts:
        mask = 0
        for tok in lane.strip().lower().split(';'):
            tok = tok.strip()
            bit = _TURN_MAP.get(tok, 0)
            if bit:
                mask |= bit
                if bit != LANE_THRU:
                    any_non_thru = True
        if not mask:
            mask = LANE_THRU
        out.append(mask)
    return out if any_non_thru else []


def parse_symbols(raw: str) -> int:
    if not raw:
        return 0
    m = 0
    for tok in raw.lower().replace('|', ';').split(';'):
        tok = tok.strip()
        if not tok:
            continue
        if 'airport' in tok or 'aero' in tok:
            m |= SYM_AIRPORT
        elif 'ferry' in tok or 'harbour' in tok or 'harbor' in tok or tok == 'port' or 'seaport' in tok:
            m |= SYM_FERRY
        elif 'service' in tok or 'rest' in tok or 'fuel' in tok or 'parking' in tok or 'food' in tok:
            m |= SYM_SERVICES
        elif 'motorway' in tok:
            m |= SYM_MOTORWAY
    return m


def clean_sign_text(raw: str, max_bytes: int, sep: str = ' / ') -> str:
    if not raw:
        return ''
    parts = []
    seen = set()
    for p in raw.replace('|', ';').split(';'):
        p = ' '.join(p.strip().split())
        if p and p.lower() not in seen:
            seen.add(p.lower())
            parts.append(p)
        if len(parts) >= 2:
            break
    txt = sep.join(parts)
    b = txt.encode('utf-8')
    while len(b) > max_bytes and txt:
        txt = txt[:-1]
        b = txt.encode('utf-8')
    return txt.strip()


def pack_guidance(out_path: Path, route_base_edges: int, route_geom_points: int,
                  records: dict[int, dict]) -> dict:
    """Write a sorted CPG1 guidance.cpg binary from {phys_arc: record_dict}."""
    sorted_ids = sorted(aid for aid in records if 0 <= aid < route_base_edges)
    idx_buf = bytearray()
    data_buf = bytearray()
    sign_count = 0
    lane_count_total = 0

    for aid in sorted_ids:
        rec = records[aid]
        lanes = [int(x) & 0x3f for x in (rec.get('lanes') or [])[:8]]
        exit_b = clean_sign_text(rec.get('exit_ref', ''), 15, '/').encode('utf-8')
        shield_b = clean_sign_text(rec.get('shield_ref', ''), 19, ' ').encode('utf-8')
        dest_b = clean_sign_text(rec.get('dest', ''), 63, ' / ').encode('utf-8')
        has_lanes = len(lanes) >= 2
        has_sign = bool(dest_b or shield_b)
        if not has_lanes and not has_sign:
            continue
        tier = max(0, min(2, int(rec.get('tier', TIER_MOTORWAY))))
        syms = int(rec.get('symbols', 0)) & 0x0f
        flags = (FLAG_HAS_LANES if has_lanes else 0) | (FLAG_HAS_SIGN if has_sign else 0)
        flags |= (tier << 2) | (syms << 4)

        idx_buf.extend(CPG_IDX.pack(aid, len(data_buf)))
        data_buf.append(flags)
        data_buf.append(len(lanes) if has_lanes else 0)
        if has_lanes:
            data_buf.extend(lanes)
            lane_count_total += 1
        if has_sign:
            data_buf.append(len(exit_b))
            data_buf.extend(exit_b)
            data_buf.append(len(shield_b))
            data_buf.extend(shield_b)
            data_buf.append(len(dest_b))
            data_buf.extend(dest_b)
            sign_count += 1

    count = len(idx_buf) // CPG_IDX.size
    index_off = CPG_HDR.size
    data_off = index_off + len(idx_buf)
    tmp = out_path.with_suffix(out_path.suffix + '.new')
    out_path.parent.mkdir(parents=True, exist_ok=True)
    with tmp.open('wb') as f:
        f.write(CPG_HDR.pack(CPG_MAGIC, CPG_VER, 0, route_base_edges, route_geom_points,
                             count, index_off, data_off))
        f.write(idx_buf)
        f.write(data_buf)
        f.flush()
    tmp.replace(out_path)
    return {
        'records': count,
        'lane_records': lane_count_total,
        'signboard_records': sign_count,
        'bytes': out_path.stat().st_size,
    }


def read_route_way_table(route_path: Path):
    """Read header, base arc classes, first/last geom points, and trailing u64 way_ids from CPR2 v5."""
    with route_path.open('rb') as f:
        raw_hdr = f.read(CPR_HDR.size)
        if len(raw_hdr) != CPR_HDR.size:
            raise ValueError('Short CPR2 header')
        hdr = CPR_HDR.unpack(raw_hdr)
        magic, ver, flags = hdr[0], hdr[1], hdr[2]
        if magic != b'CPR2' or ver != 5:
            raise ValueError(f'Unsupported route file: {magic!r} v{ver}')
        if not (flags & 2):
            raise ValueError('route.cpr lacks trailing OSM way_id table (flags bit 1)')
        base_edges = hdr[5]
        geom_points = hdr[12]
        base_off = hdr[18]
        geom_off = hdr[23]
        way_off = geom_off + geom_points * 8

        f.seek(base_off)
        cls_arr = bytearray(base_edges)
        gfirst_arr = []
        gcnt_arr = []
        for i in range(base_edges):
            b = CPR_BASE.unpack(f.read(CPR_BASE.size))
            gfirst_arr.append(b[1])
            gcnt_arr.append(b[4])
            cls_arr[i] = b[6]

        # Read first and last point of each base arc to detect forward vs backward way orientation
        endpoints = []
        for i in range(base_edges):
            gc = gcnt_arr[i]
            if gc >= 2:
                f.seek(geom_off + gfirst_arr[i] * 8)
                p0 = struct.unpack('<ii', f.read(8))
                f.seek(geom_off + (gfirst_arr[i] + gc - 1) * 8)
                p1 = struct.unpack('<ii', f.read(8))
                endpoints.append((p0, p1))
            else:
                endpoints.append(((0, 0), (0, 0)))

        f.seek(way_off)
        way_bytes = f.read(base_edges * 8)
        if len(way_bytes) != base_edges * 8:
            raise ValueError('Truncated way_id table in route.cpr')
        way_ids = struct.unpack(f'<{base_edges}Q', way_bytes)
    return base_edges, geom_points, cls_arr, endpoints, way_ids


def build_from_pbf(pbf_path: Path, route_path: Path, out_path: Path) -> dict:
    import osmium

    base_edges, geom_points, cls_arr, endpoints, way_ids = read_route_way_table(route_path)
    wanted_ways = set(way_ids)
    way_info: dict[int, dict] = {}
    junction_refs: dict[int, str] = {}

    class Handler(osmium.SimpleHandler):
        def node(self, n):
            jref = n.tags.get('junction:ref') or n.tags.get('ref')
            if jref and n.tags.get('highway') == 'motorway_junction':
                junction_refs[n.id] = jref

        def way(self, w):
            if w.id not in wanted_ways:
                return
            t = w.tags
            hw = t.get('highway', '')
            if not hw:
                return
            has_any = any(k in t for k in (
                'turn:lanes', 'turn:lanes:forward', 'turn:lanes:backward',
                'destination', 'destination:forward', 'destination:backward',
                'destination:ref', 'destination:ref:forward', 'destination:ref:backward',
                'destination:lanes', 'destination:lanes:forward', 'destination:lanes:backward'
            ))
            if not has_any:
                return
            nids = [nd.ref for nd in w.nodes]
            try:
                p_start = (round(w.nodes[0].lat * 1e5), round(w.nodes[0].lon * 1e5)) if w.nodes[0].location.valid() else None
                p_end = (round(w.nodes[-1].lat * 1e5), round(w.nodes[-1].lon * 1e5)) if w.nodes[-1].location.valid() else None
            except Exception:
                p_start = p_end = None
            tier = TIER_MOTORWAY if hw.startswith('motorway') else (TIER_PRIMARY if hw.startswith(('trunk', 'primary')) else TIER_URBAN)
            way_info[w.id] = {
                'tier': tier,
                'p_start': p_start,
                'p_end': p_end,
                'first_nid': nids[0] if nids else 0,
                'tl': t.get('turn:lanes', ''),
                'tl_f': t.get('turn:lanes:forward', ''),
                'tl_b': t.get('turn:lanes:backward', ''),
                'dest': t.get('destination', '') or t.get('destination:lanes', ''),
                'dest_f': t.get('destination:forward', '') or t.get('destination:lanes:forward', ''),
                'dest_b': t.get('destination:backward', '') or t.get('destination:lanes:backward', ''),
                'dref': t.get('destination:ref', '') or t.get('ref', ''),
                'dref_f': t.get('destination:ref:forward', ''),
                'dref_b': t.get('destination:ref:backward', ''),
                'sym': t.get('destination:symbol', '') or t.get('destination:symbol:forward', ''),
            }

    h = Handler()
    h.apply_file(str(pbf_path), locations=True)

    records: dict[int, dict] = {}
    for aid in range(base_edges):
        wid = way_ids[aid]
        info = way_info.get(wid)
        if not info:
            continue
        # Determine whether arc runs forward or backward along the OSM way
        backward = False
        if info['p_start'] and info['p_end']:
            (a0, a1) = endpoints[aid]
            d_fwd = abs(a0[0] - info['p_start'][0]) + abs(a0[1] - info['p_start'][1]) + abs(a1[0] - info['p_end'][0]) + abs(a1[1] - info['p_end'][1])
            d_rev = abs(a0[0] - info['p_end'][0]) + abs(a0[1] - info['p_end'][1]) + abs(a1[0] - info['p_start'][0]) + abs(a1[1] - info['p_start'][1])
            backward = d_rev < d_fwd

        tl_str = (info['tl_b'] if backward else info['tl_f']) or info['tl']
        dest_str = (info['dest_b'] if backward else info['dest_f']) or info['dest']
        dref_str = (info['dref_b'] if backward else info['dref_f']) or info['dref']
        lanes = parse_turn_lanes(tl_str)
        exit_ref = junction_refs.get(info['first_nid'], '') if not backward else ''
        # Only emit signboard if there is an explicit destination or motorway/primary exit ref
        has_sign = bool(dest_str or (dref_str and info['tier'] <= TIER_PRIMARY and exit_ref))
        if not lanes and not has_sign:
            continue
        records[aid] = {
            'lanes': lanes,
            'tier': info['tier'],
            'symbols': parse_symbols(info['sym']),
            'exit_ref': exit_ref,
            'shield_ref': dref_str if has_sign else '',
            'dest': dest_str if has_sign else '',
        }
    return pack_guidance(out_path, base_edges, geom_points, records)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--pbf', type=Path, required=True, help='Source .osm.pbf extract')
    ap.add_argument('--route', type=Path, required=True, help='Matching CPR2 v5 route.cpr')
    ap.add_argument('--out', type=Path, required=True, help='Output guidance.cpg sidecar')
    args = ap.parse_args()
    rep = build_from_pbf(args.pbf, args.route, args.out)
    print(f"guidance.cpg ready: {rep['records']} records ({rep['lane_records']} lanes, {rep['signboard_records']} signboards, {rep['bytes']} bytes)")


if __name__ == '__main__':
    main()
