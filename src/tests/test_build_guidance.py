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


if __name__ == '__main__':
    unittest.main()
