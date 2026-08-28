#!/usr/bin/env python3
"""Behavior-level integration tests for the ioburst command-line interface."""
import pathlib
import subprocess
import sys
import tempfile
import unittest


BIN = pathlib.Path(sys.argv[1]).resolve() if len(sys.argv) == 2 else None


class IoburstTests(unittest.TestCase):
    def run_tool(self, *args, data=b""):
        return subprocess.run([str(BIN), *args], input=data, capture_output=True, check=False)

    def test_should_copy_all_input_to_a_new_durable_output_file(self):
        with tempfile.TemporaryDirectory() as directory:
            destination = pathlib.Path(directory) / "payload.bin"
            payload = b"ioburst-" * 3000
            result = self.run_tool("--memory", "4KiB", "--output", str(destination), "--quiet", data=payload)
            self.assertEqual(result.returncode, 0, result.stderr.decode())
            self.assertEqual(destination.read_bytes(), payload)

    def test_should_refuse_to_overwrite_an_existing_output_file(self):
        with tempfile.TemporaryDirectory() as directory:
            destination = pathlib.Path(directory) / "existing.bin"
            destination.write_bytes(b"original")
            result = self.run_tool("--output", str(destination), "--quiet", data=b"replacement")
            self.assertEqual(result.returncode, 73)
            self.assertEqual(destination.read_bytes(), b"original")

    def test_should_replace_existing_file_only_when_force_is_explicit(self):
        with tempfile.TemporaryDirectory() as directory:
            destination = pathlib.Path(directory) / "existing.bin"
            destination.write_bytes(b"original")
            result = self.run_tool("--output", str(destination), "--force", "--quiet", data=b"replacement")
            self.assertEqual(result.returncode, 0, result.stderr.decode())
            self.assertEqual(destination.read_bytes(), b"replacement")

    def test_should_support_full_metadata_sync_for_a_regular_file(self):
        with tempfile.TemporaryDirectory() as directory:
            destination = pathlib.Path(directory) / "full-sync.bin"
            result = self.run_tool("--output", str(destination), "--sync", "full", "--quiet", data=b"metadata")
            self.assertEqual(result.returncode, 0, result.stderr.decode())
            self.assertEqual(destination.read_bytes(), b"metadata")

    def test_should_reject_malformed_or_too_small_memory_size(self):
        for size in ("garbage", "4095", "1MiBjunk", "-1"):
            with self.subTest(size=size):
                result = self.run_tool("--memory", size, data=b"")
                self.assertEqual(result.returncode, 64)

    def test_should_require_no_sync_when_stdout_is_a_pipe(self):
        result = self.run_tool("--quiet", data=b"payload")
        self.assertEqual(result.returncode, 65)
        self.assertIn(b"regular file", result.stderr)

    def test_should_forward_stream_when_sync_is_disabled(self):
        payload = b"stream-data" * 800
        result = self.run_tool("--sync", "none", "--quiet", data=payload)
        self.assertEqual(result.returncode, 0, result.stderr.decode())
        self.assertEqual(result.stdout, payload)

    def test_should_tee_after_writing_the_durable_output(self):
        with tempfile.TemporaryDirectory() as directory:
            destination = pathlib.Path(directory) / "payload.bin"
            payload = b"tee-data" * 800
            result = self.run_tool("--memory", "4KiB", "--output", str(destination), "--tee", "--quiet", data=payload)
            self.assertEqual(result.returncode, 0, result.stderr.decode())
            self.assertEqual(destination.read_bytes(), payload)
            self.assertEqual(result.stdout, payload)

    def test_should_reject_tee_without_an_owned_output_file(self):
        result = self.run_tool("--tee", data=b"")
        self.assertEqual(result.returncode, 64)

    def test_should_return_success_for_help_and_version_requests(self):
        for option in ("--help", "--version"):
            with self.subTest(option=option):
                result = self.run_tool(option)
                self.assertEqual(result.returncode, 0, result.stderr.decode())

    def test_should_reject_invalid_synchronization_mode(self):
        result = self.run_tool("--sync", "invalid", data=b"")
        self.assertEqual(result.returncode, 64)

    def test_should_report_a_write_failure_from_the_owned_target(self):
        if not sys.platform.startswith("linux"):
            self.skipTest("/dev/full is a Linux test device")
        result = self.run_tool("--output", "/dev/full", "--force", "--sync", "none", "--quiet", data=b"payload")
        self.assertEqual(result.returncode, 74)
        self.assertIn(b"writing output", result.stderr)


if __name__ == "__main__":
    if BIN is None or not BIN.is_file():
        raise SystemExit("usage: test_ioburst.py /path/to/ioburst")
    unittest.main(argv=[sys.argv[0]])
