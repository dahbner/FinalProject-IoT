"""Unit tests of tools/export_dynamo.py (RF18), without AWS.

The table is a fake that only answers Query and fails on any other call, so
the tests also prove the exporter is read only.

Usage, from the project root:
    python -m unittest discover -s lambda/tests -v
"""
import csv
import importlib.util
import json
import tempfile
import unittest
from decimal import Decimal
from pathlib import Path

_SOURCE = Path(__file__).resolve().parents[2] / "tools" / "export_dynamo.py"
_SPEC = importlib.util.spec_from_file_location("export_dynamo", _SOURCE)
exporter = importlib.util.module_from_spec(_SPEC)
_SPEC.loader.exec_module(exporter)

VENT = "smartloft-739264-vent"
LIGHTS = "smartloft-739264-lights"
NOW_MS = 1796900000000


class ReadOnlyTable:
    """Answers Query from a list of items, two per page; anything else fails."""

    def __init__(self, items, page_size=2):
        self.items = items
        self.page_size = page_size
        self.queries = []

    def query(self, **kwargs):
        self.queries.append(kwargs)
        values = kwargs["ExpressionAttributeValues"]
        matches = [i for i in self.items if i["thingName"] == values[":t"]
                   and values[":from"] <= i["timestamp"] <= values[":to"]]
        start = kwargs.get("ExclusiveStartKey", 0)
        page = {"Items": matches[start:start + self.page_size]}
        if start + self.page_size < len(matches):
            page["LastEvaluatedKey"] = start + self.page_size
        return page

    def __getattr__(self, name):
        raise AssertionError(f"the exporter must only Query, it called {name}")


def item(thing, timestamp, **extra):
    return dict({"thingName": thing, "timestamp": Decimal(timestamp),
                 "seq": Decimal(timestamp % 1000), "storedTs": Decimal(timestamp + 300)},
                **extra)


class ExportTest(unittest.TestCase):

    def test_rf18_queries_each_thing_with_the_reserved_word_alias(self):
        table = ReadOnlyTable([])
        exporter.export(table, [VENT, LIGHTS], 10, 20, NOW_MS)
        self.assertEqual([q["ExpressionAttributeValues"][":t"] for q in table.queries],
                         [VENT, LIGHTS])
        self.assertEqual(table.queries[0]["ExpressionAttributeNames"], {"#ts": "timestamp"})
        self.assertIn("BETWEEN", table.queries[0]["KeyConditionExpression"])

    def test_rf18_follows_every_page(self):
        table = ReadOnlyTable([item(VENT, 1000 + n) for n in range(5)])
        document = exporter.export(table, [VENT], 0, 10**13, NOW_MS)
        self.assertEqual(len(document["items"]), 5)
        self.assertEqual(len(table.queries), 3)  # pages of 2, 2 and 1

    def test_rf18_filters_by_date_range(self):
        table = ReadOnlyTable([item(VENT, 100), item(VENT, 500), item(VENT, 900)])
        document = exporter.export(table, [VENT], 400, 600, NOW_MS)
        self.assertEqual([i["timestamp"] for i in document["items"]], [500])

    def test_rf18_converts_dynamodb_types_to_json_types(self):
        names = {"light_living": "salón", "light_desk": "escritorio"}
        table = ReadOnlyTable([item(LIGHTS, 1000, gasPct=Decimal("22.5"), lightNames=names)])
        exported = exporter.export(table, [LIGHTS], 0, 10**13, NOW_MS)["items"][0]
        self.assertIsInstance(exported["timestamp"], int)
        self.assertEqual(exported["gasPct"], 22.5)
        self.assertIsInstance(exported["gasPct"], float)
        self.assertEqual(exported["lightNames"], names)

    def test_rf18_items_sorted_by_thing_then_time(self):
        table = ReadOnlyTable([item(VENT, 300), item(VENT, 100), item(LIGHTS, 200)])
        document = exporter.export(table, [VENT, LIGHTS], 0, 10**13, NOW_MS)
        self.assertEqual([(i["thingName"], i["timestamp"]) for i in document["items"]],
                         [(LIGHTS, 200), (VENT, 100), (VENT, 300)])

    def test_rf18_data_js_has_the_format_the_dashboard_reads(self):
        table = ReadOnlyTable([item(VENT, 1000)])
        text = exporter.data_js(exporter.export(table, [VENT], 0, 10**13, NOW_MS))
        prefix = "window.SMARTLOFT_DATA = "
        line = text.splitlines()[1]
        self.assertTrue(line.startswith(prefix) and line.endswith(";"))
        data = json.loads(line[len(prefix):-1])
        self.assertEqual(data["exportedAt"], NOW_MS)
        self.assertEqual(data["items"][0]["thingName"], VENT)
        self.assertIn("Query", data["source"])

    def test_rf18_default_things_are_both_products_of_the_home(self):
        self.assertEqual(exporter.thing_names("739264"), [VENT, LIGHTS])

    def test_rf18_date_range_uses_whole_local_days(self):
        from_ms, to_ms = exporter.time_range("2026-12-10", "2026-12-10", NOW_MS)
        self.assertEqual(to_ms - from_ms, 24 * 3600 * 1000 - 1)
        # 00:00 in Bolivia (UTC-4) is 04:00 UTC.
        self.assertEqual(from_ms % (24 * 3600 * 1000), 4 * 3600 * 1000)

    def test_rf18_default_range_is_the_last_days_up_to_now(self):
        from_ms, to_ms = exporter.time_range(None, None, NOW_MS)
        self.assertEqual(to_ms, NOW_MS)
        self.assertEqual(to_ms - from_ms, exporter.DEFAULT_DAYS * 24 * 3600 * 1000)

    def test_rf18_csv_is_readable_by_analyze_log(self):
        names = {"light_living": "salón"}
        rows = [exporter.plain(item(LIGHTS, 1000, lightNames=names))]
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "items.csv"
            exporter.write_csv(path, rows)
            with open(path, encoding="utf-8", newline="") as handle:
                read = list(csv.DictReader(handle))
        self.assertEqual(read[0]["seq"], "0")
        self.assertEqual(read[0]["storedTs"], "1300")
        self.assertEqual(json.loads(read[0]["lightNames"]), names)

    def test_rf18_atomic_write_leaves_no_temporary_file(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "data" / "data.js"
            exporter.write_atomically(path, "window.SMARTLOFT_DATA = {};\n")
            self.assertEqual(path.read_text(encoding="utf-8"), "window.SMARTLOFT_DATA = {};\n")
            self.assertEqual([p.name for p in path.parent.iterdir()], ["data.js"])


if __name__ == "__main__":
    unittest.main()
