import unittest
import os
import subprocess
import runpy
from pathlib import Path


_BUILD_REPORT = runpy.run_path(str(Path(__file__).parents[1] / "build-report.py"))
phase_accounting = _BUILD_REPORT["phase_accounting"]
translation_unit_trace_coverage = _BUILD_REPORT["translation_unit_trace_coverage"]
translation_unit_rows = _BUILD_REPORT["translation_unit_rows"]
translation_unit_work_summary = _BUILD_REPORT["translation_unit_work_summary"]


class BuildTimingAccountingTests(unittest.TestCase):
    def test_phase_report_separates_exclusive_and_overlapping_wall_time(self):
        events = [
            {"event": "phase.started", "phase": "preflight", "elapsed_ms": 0.0},
            {"event": "phase.started", "phase": "nested", "elapsed_ms": 250.0},
            {"event": "phase.completed", "phase": "nested", "duration_ms": 500.0,
             "elapsed_ms": 750.0},
            {"event": "phase.completed", "phase": "preflight", "duration_ms": 1000.0,
             "elapsed_ms": 1000.0},
        ]
        report = phase_accounting(events, 1250.0)

        self.assertTrue(report["available"])
        self.assertEqual(report["phase_interval_sum_ms"], 1500.0)
        self.assertEqual(report["phase_coverage_union_ms"], 1000.0)
        self.assertEqual(report["phase_overlap_excess_ms"], 500.0)
        self.assertEqual(report["shared_phase_wall_ms"], 500.0)
        self.assertEqual(report["exclusive_phase_wall_ms"], 500.0)
        self.assertEqual(report["unphased_wall_ms"], 250.0)
        self.assertEqual(report["exclusive_by_phase_ms"], {"preflight": 500.0})

    def test_phase_end_can_be_derived_for_legacy_records(self):
        report = phase_accounting([
            {"event": "phase.started", "phase": "compile", "elapsed_ms": 10.0},
            {"event": "phase.completed", "phase": "compile", "duration_ms": 20.0},
        ], 100.0)
        self.assertTrue(report["available"])
        self.assertEqual(report["phase_end_basis"],
                         ["derived_from_start_and_duration"])
        self.assertEqual(report["exclusive_by_phase_ms"], {"compile": 20.0})

    def test_failed_phase_has_a_measured_interval(self):
        report = phase_accounting([
            {"event": "phase.started", "phase": "preflight", "elapsed_ms": 4.0},
            {"event": "phase.failed", "phase": "preflight", "elapsed_ms": 19.5,
             "duration_ms": 15.5, "result": "failed"},
        ], 25.0)
        self.assertTrue(report["available"])
        self.assertEqual(report["phase_interval_sum_ms"], 15.5)
        self.assertEqual(report["exclusive_by_phase_ms"], {"preflight": 15.5})

    def test_trace_coverage_counts_terminal_translation_unit_records(self):
        events = [
            {"event": "translation_unit.started", "path": "a.cpp"},
            {"event": "translation_unit.completed", "path": "a.cpp",
             "source_path": "a.cpp", "object_path": "objects/a.o", "status": "compiled",
             "queue_wait_ms": 1.25, "compile_duration_ms": 90.0,
             "started_elapsed_ms": 2.0, "ended_elapsed_ms": 92.0},
            {"event": "translation_unit.completed", "path": "b.cpp",
             "status": "skipped", "object_path": "objects/b.o",
             "queue_wait_ms": 0.0, "compile_duration_ms": 0.0},
        ]
        coverage = translation_unit_trace_coverage(events)
        self.assertEqual(coverage["records"], 2)
        self.assertEqual(coverage["with_source_identity"], 2)
        self.assertEqual(coverage["with_source_path_field"], 1)
        self.assertEqual(coverage["with_object_path"], 2)
        self.assertEqual(coverage["with_queue_wait_ms"], 2)
        self.assertEqual(coverage["with_compile_duration_ms_field"], 2)
        self.assertEqual(coverage["with_started_elapsed_ms"], 1)
        self.assertEqual(coverage["with_end_elapsed_available"], 1)
        rows = translation_unit_rows(events)
        self.assertEqual(len(rows), 2)
        self.assertEqual(rows[0]["source_path"], "a.cpp")
        self.assertEqual(rows[0]["object_path"], "objects/a.o")
        self.assertEqual(rows[0]["compile_duration_ms"], 90.0)
        self.assertEqual(rows[1]["source_path"], "b.cpp")
        self.assertEqual(rows[1]["compile_invoked"], False)
        self.assertEqual(rows[1]["compile_duration_ms"], 0.0)
        work = translation_unit_work_summary(rows)
        self.assertTrue(work["complete"])
        self.assertEqual(work["compiler_invocations"], 1)
        self.assertEqual(work["compile_duration_sum_ms"], 90.0)

    def test_legacy_compile_seconds_are_normalized_to_milliseconds(self):
        events = [{"event": "translation_unit.completed", "path": "legacy.cpp",
                   "status": "compiled", "seconds": 0.123}]
        coverage = translation_unit_trace_coverage(events)
        row = translation_unit_rows(events)[0]
        self.assertEqual(coverage["with_compile_duration_ms_field"], 0)
        self.assertEqual(coverage["with_compile_duration_available"], 1)
        self.assertEqual(row["compile_duration_ms"], 123.0)
        self.assertEqual(row["compile_duration_basis"], "legacy_seconds")
        self.assertIsNone(row["object_path"])

    def test_unknown_legacy_cancel_state_does_not_claim_complete_compile_sum(self):
        rows = translation_unit_rows([
            {"event": "translation_unit.completed", "path": "cancelled.cpp",
             "status": "cancelled", "seconds": 0.8},
        ])
        work = translation_unit_work_summary(rows)
        self.assertFalse(work["complete"])
        self.assertEqual(work["unknown_invocation_state"], 1)
        self.assertEqual(work["compile_duration_sum_ms"], 0.0)

from devscripts.game_build_worker import (
    PRIORITY_CLASSES,
    build_tool_creation_flags,
    is_unsupported_time_report,
    parse_gcc_time_report,
)


class GccTimeReportTests(unittest.TestCase):
    def test_parses_phase_wall_times_and_total(self):
        output = """compiler diagnostic before report
Time variable                                   usr           sys          wall           GGC
 phase parsing                    :   1.25 ( 25%)   0.20 ( 10%)   1.45 ( 22%)  120M ( 8%)
 phase opt and generate            :   2.00 ( 40%)   0.30 ( 15%)   2.30 ( 35%)  200M (13%)
 TOTAL                              :   5.00           2.00           6.50           1.5G
"""

        report = parse_gcc_time_report(output)

        self.assertEqual(report["status"], "parsed")
        self.assertFalse(report["truncated"])
        self.assertEqual(len(report["rows"]), 3)
        self.assertEqual(report["rows"][0]["phase"], "phase parsing")
        self.assertEqual(report["rows"][0]["wall_seconds"], 1.45)
        self.assertEqual(report["rows"][0]["wall_percent"], 22)
        self.assertEqual(report["rows"][0]["ggc"], {
            "value": 120.0, "unit": "M", "percent": 8,
        })
        self.assertEqual(report["rows"][-1]["phase"], "TOTAL")
        self.assertEqual(report["rows"][-1]["wall_seconds"], 6.5)

    def test_missing_report_is_explicit_and_nonfatal(self):
        report = parse_gcc_time_report("compiled successfully\n")

        self.assertEqual(report, {
            "format": "gcc-ftime-report", "status": "missing", "rows": [],
        })

    def test_unparsed_report_keeps_only_a_bounded_excerpt(self):
        output = "Time variable usr sys wall GGC\nphase parsing: unavailable\n"
        report = parse_gcc_time_report(output)

        self.assertEqual(report["status"], "empty")
        self.assertIn("phase parsing: unavailable", report["excerpt"])
        self.assertLessEqual(len(report["excerpt"]), 1600)

    def test_parses_wall_only_report_format(self):
        report = parse_gcc_time_report("""Time variable                                   wall          GGC
 phase parsing                    :   1.45 ( 22%)  120M ( 8%)
 TOTAL                              :   6.50           1.5G
""")

        self.assertEqual(report["status"], "parsed")
        self.assertEqual(report["rows"][0]["wall_seconds"], 1.45)
        self.assertEqual(report["rows"][0]["wall_percent"], 22)
        self.assertNotIn("user_seconds", report["rows"][0])
        self.assertEqual(report["rows"][0]["ggc"]["unit"], "M")
        self.assertEqual(report["rows"][-1]["wall_seconds"], 6.5)

    def test_report_rows_are_bounded(self):
        rows = "\n".join(
            f" phase {i} : 1.0 0.1 1.1 2M" for i in range(3))
        report = parse_gcc_time_report(
            "Time variable usr sys wall GGC\n" + rows, max_rows=2)

        self.assertEqual(len(report["rows"]), 2)
        self.assertTrue(report["truncated"])

    def test_report_at_row_limit_is_not_marked_truncated(self):
        rows = "\n".join(
            f" phase {i} : 1.0 0.1 1.1 2M" for i in range(2))
        report = parse_gcc_time_report(
            "Time variable usr sys wall GGC\n" + rows, max_rows=2)

        self.assertEqual(len(report["rows"]), 2)
        self.assertFalse(report["truncated"])

    def test_only_flag_rejection_enables_optional_fallback(self):
        self.assertTrue(is_unsupported_time_report(
            "g++.exe: error: unrecognized command-line option '-ftime-report'"))
        self.assertTrue(is_unsupported_time_report(
            "error: unknown argument '-ftime-report'"))
        self.assertFalse(is_unsupported_time_report(
            "undefined reference to '-ftime-report'"))
        self.assertFalse(is_unsupported_time_report(
            "g++.exe: fatal error: source file not found"))

    @unittest.skipUnless(os.name == "nt", "Windows process flags only")
    def test_compiler_child_flags_include_requested_priority(self):
        flags = build_tool_creation_flags("high")

        self.assertEqual(flags & PRIORITY_CLASSES["high"],
                         PRIORITY_CLASSES["high"])
        self.assertEqual(flags & subprocess.CREATE_NO_WINDOW,
                         subprocess.CREATE_NO_WINDOW)


if __name__ == "__main__":
    unittest.main()
