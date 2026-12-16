"""Run from the project root with python -m unittest discover -s tests."""

import unittest
from unittest.mock import patch

from tools import check_wled


class WledReadTests(unittest.TestCase):
    @patch("tools.check_wled.http.client.HTTPConnection")
    def test_one_get_no_writes(self, client):
        connection = client.return_value
        response = connection.getresponse.return_value
        response.status = 200
        response.read.return_value = b'{"on":false,"bri":97}'
        state = check_wled.read_state("192.0.2.1")
        client.assert_called_once_with("192.0.2.1", 80, timeout=3)
        connection.request.assert_called_once_with(
            "GET", "/json/state", headers={"Accept": "application/json"}
        )
        connection.close.assert_called_once()
        self.assertIn("Power off, stored brightness 97/255", check_wled.summarise(state))

    @patch("tools.check_wled.http.client.HTTPConnection")
    def test_rejects_redirects_bad_json_and_large_replies(self, client):
        connection = client.return_value
        response = connection.getresponse.return_value
        for status, data in [(302, b"{}"), (200, b"bad"), (200, b"x" * 262145)]:
            with self.subTest(status=status, size=len(data)):
                connection.reset_mock()
                response.status = status
                response.read.return_value = data
                with self.assertRaises(ValueError):
                    check_wled.read_state("192.0.2.1")
                self.assertEqual(connection.request.call_count, 1)
                connection.close.assert_called_once()

    def test_main_segment_uses_id(self):
        state = {"on": True, "bri": 128, "mainseg": 3, "seg": [
            {"id": 0, "col": [[0, 0, 0]]},
            {"id": 3, "col": [[10, 20, 30, 40]]},
        ]}
        self.assertIn("main segment 3, primary colour [10, 20, 30, 40]",
                      check_wled.summarise(state))

    def test_missing_colour_still_reports_power(self):
        state = {"on": True, "bri": 255, "mainseg": 0, "seg": [{"id": 0}]}
        summary = check_wled.summarise(state)
        self.assertIn("Power on", summary)
        self.assertIn("colour unavailable", summary)

    def test_rejects_bad_state(self):
        for bad in [None, [], {}, {"on": 1, "bri": 1}, {"on": False, "bri": True},
                    {"on": True, "bri": 0}, {"on": True, "bri": 256}]:
            with self.subTest(state=bad), self.assertRaises(ValueError):
                check_wled.summarise(bad)


if __name__ == "__main__":
    unittest.main()
