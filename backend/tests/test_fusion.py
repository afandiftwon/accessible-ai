import unittest

from app.services.fusion import classify_distance


class FusionTests(unittest.TestCase):
    def test_distance_thresholds(self):
        self.assertEqual(classify_distance(100.1, True), "AMAN")
        self.assertEqual(classify_distance(100.0, True), "WASPADA")
        self.assertEqual(classify_distance(50.0, True), "WASPADA")
        self.assertEqual(classify_distance(49.9, True), "BAHAYA")

    def test_invalid_distance_is_unknown(self):
        self.assertEqual(classify_distance(None, False), "UNKNOWN")


if __name__ == "__main__":
    unittest.main()
