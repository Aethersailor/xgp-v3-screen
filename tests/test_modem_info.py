# SPDX-License-Identifier: GPL-3.0-or-later
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "files"))
from modem_info import format_qmodem_info


class QModemTest(unittest.TestCase):
    def test_scalar_zero(self):
        info = {"info": [{"modem_info": [{"key": "CQI", "value": 0}]}]}
        self.assertIn("cqi:0", format_qmodem_info(info).splitlines())

    def test_directional_readings(self):
        info = {"info": [{"modem_info": [
            {"key": "CQI", "value": 1},
            {"key": "CQI DL", "value": 0},
            {"key": "CQI UL", "value": 4},
        ]}]}
        self.assertIn("cqi:DL 0 UL 4", format_qmodem_info(info).splitlines())

    def test_scalar_progress_bar(self):
        info = {"info": [{"modem_info": [{
            "key": "CQI", "value": 5, "type": "progress_bar", "class": "Cell Information",
            "min_value": 0, "max_value": 15, "unit": "",
        }]}]}
        lines = format_qmodem_info(info).splitlines()
        self.assertIn("cqi:5", lines)
        self.assertIn("signal0name:CQI", lines)


if __name__ == "__main__":
    unittest.main()
