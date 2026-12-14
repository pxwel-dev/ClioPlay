from pathlib import Path
import sys,unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from evaluate_predictive_receipts import evaluate
BASE=' nominal_ds=100 a6_ds=150 legacy_ds=180 supported_ds=80 context_ds=40 elapsed_ds=160'
EXTRA=' adaptive_ds=155 adaptive_support_ds=30 robust_ds=160 robust_support_ds=40 a7_ds=170 weather_support_ds=20 point_ds=160 point_j2_support_ds=40 point_a7_support_ds=0'
ROW='PE RECEIPT v5'+BASE+EXTRA
LATER='PE LATER RECEIPT v5'+BASE+EXTRA
class Receipts(unittest.TestCase):
    def test_valid_and_bad(self):
        r=evaluate(['PE ISSUE v1','PE ISSUE v1','PE DROP v1',ROW,ROW.replace('supported_ds=80','supported_ds=0'),'PE RECEIPT v3 nominal_ds=1','irrelevant'])
        self.assertEqual((r['issued_in_log'],r['dropped_in_log'],r['valid_completed_receipts'],r['malformed_or_unsupported_receipts']),(2,1,1,2));self.assertEqual(r['a6']['mae_s'],1);self.assertEqual(r['nominal']['bias_s'],-6);self.assertEqual(r['legacy']['bias_s'],2);self.assertEqual(r['mean_nominal_cost_support_fraction'],.8)
    def test_later_and_matched(self):
        r=evaluate([ROW,LATER,LATER.replace('robust_support_ds=40','robust_support_ds=41')]);self.assertEqual((r['valid_completed_receipts'],r['later_landmark']['valid'],r['malformed_or_unsupported_receipts']),(1,1,1))
        self.assertEqual(r['adaptive']['candidate']['mae_s'],.5);self.assertEqual(r['a7']['candidate']['mae_s'],1);self.assertEqual(r['robust']['candidate']['mae_s'],0);self.assertEqual(r['adaptive_intersection']['j1']['mae_s'],.5);self.assertEqual(r['adaptive_intersection']['j2']['mae_s'],0)
    def test_neutral_and_weather_only(self):
        neutral=EXTRA.replace('point_ds=160 point_j2_support_ds=40','point_ds=150 point_j2_support_ds=0').replace('adaptive_ds=155 adaptive_support_ds=30','adaptive_ds=150 adaptive_support_ds=0').replace('robust_ds=160 robust_support_ds=40','robust_ds=150 robust_support_ds=0');neutral=neutral.replace('point_ds=150 point_j2_support_ds=0 point_a7_support_ds=0','point_ds=170 point_j2_support_ds=0 point_a7_support_ds=20');none=neutral.replace('a7_ds=170 weather_support_ds=20 point_ds=170 point_j2_support_ds=0 point_a7_support_ds=20','a7_ds=150 weather_support_ds=0 point_ds=150 point_j2_support_ds=0 point_a7_support_ds=0')
        r=evaluate(['PE RECEIPT v5'+BASE+none,'PE LATER RECEIPT v5'+BASE+neutral,'PE LATER RECEIPT v5'+BASE+none,ROW.replace('adaptive_support_ds=30','adaptive_support_ds=0')]);self.assertEqual((r['valid_completed_receipts'],r['later_landmark']['valid'],r['malformed_or_unsupported_receipts']),(1,1,2));self.assertEqual(r['later_landmark']['a7']['candidate']['n'],1)
    def test_empty(self):
        r=evaluate([]);self.assertEqual(r['valid_completed_receipts'],0);self.assertIsNone(r['a6']['mae_s'])
if __name__=='__main__':unittest.main()
