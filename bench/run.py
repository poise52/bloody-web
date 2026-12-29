#!/usr/bin/env python3
"""Reproducible local benchmark suite for bloody-web using only Python stdlib."""

from __future__ import annotations

import argparse
import json
import os
import platform
import re
import shutil
import statistics
import subprocess
import sys
import tempfile
import time
from pathlib import Path
from typing import Any

SCHEMA = "bloody-web-bench/v1"
BENCH_DIR = Path(__file__).resolve().parent
REPO_ROOT = BENCH_DIR.parent

BENCH_MAIN_BLOOD = """\
// Pure-Blood microbenchmarks for JSON-RPC dispatch, request parsing, and binary frame header decode.
namespace ipc_bench

priv fn ping_handler(call: web_core.IpcCall) -> web_core.HandlerOutcome {
    let _ = call
    web_core.HandlerOutcome.Ok { body: "\\"pong\\"" }
}

pub fn bench_ipc_dispatch_ping(mut b: std.perf.Bencher) -> u64 {
    let registry = web_core.CommandRegistry.new()
    registry.register_public("ping", .None, ping_handler)
    let acc: u64 = 0u64
    while b.step() {
        let resp = registry.dispatch(b"{\\"id\\":42,\\"cmd\\":\\"ping\\"}", [])
        if resp.ok {
            acc = acc.wrapping_add(1u64)
        }
    }
    acc
}

pub fn bench_ipc_parse_ping(mut b: std.perf.Bencher) -> u64 {
    let payload = b"{\\"id\\":42,\\"cmd\\":\\"ping\\"}"
    let fallback = web_core.JsonRpcRequest { id: 0, cmd: "", params: "", has_params: false }
    let acc: u64 = 0u64
    while b.step() {
        let req = web_core.parse_jsonrpc_request(payload) ?? fallback
        if req.cmd.len() == 4 {
            acc = acc.wrapping_add(req.id)
        }
    }
    acc
}

pub fn bench_binary_frame_header_decode(mut b: std.perf.Bencher) -> u64 {
    let header = web_core.BinaryFrameHeader.new(9, 4242, 5)
    let frame = header.to_fixed()
    let acc: u64 = 0u64
    while b.step() {
        let parsed = web_core.BinaryFrameHeader.parse_header(frame) ?? header
        acc = acc.wrapping_add(parsed.req_id.to_u64())
    }
    acc
}
"""

BENCH_PACKAGE_BLOOD = """\
// Pure-Blood IPC microbenchmark package with explicit empty capabilities and web_core dependency.
Package {
    name: "ipc_bench"
    version: "0.1.0"
    caps: []
    test_caps: []
    deps: [
        Dep { name: "web_core" }
    ]
}
"""

BENCH_WORKSPACE_BLOOD = """\
// Temporary benchmark workspace isolating copied web_core plus the IPC microbenchmark package.
Workspace {
    members: [
        "web_core",
        "ipc_bench",
    ]
}
"""

REFERENCE_BASELINES = [
    {
        "framework": "Tauri v2",
        "kind": "reference",
        "implementation": "Rust runtime + OS WebView (WRY/TAO)",
        "binary_size": "~2.5-10 MiB (app binary/bundle varies by platform)",
        "runtime_footprint": "~40-120 MiB RSS (OS WebView helper processes vary)",
        "source": "https://v2.tauri.app/ and https://github.com/tauri-apps/tauri",
        "note": "Indicative published/community range, not measured on this host.",
    },
    {
        "framework": "Wails v2",
        "kind": "reference",
        "implementation": "Go runtime + OS WebView (WKWebView/WebKit2GTK/WebView2)",
        "binary_size": "~4-15 MiB (Go runtime and bindings; platform dependent)",
        "runtime_footprint": "~60-180 MiB RSS (OS WebView helper processes vary)",
        "source": "https://wails.io/ and https://github.com/wailsapp/wails",
        "note": "Indicative published/community range, not measured on this host.",
    },
    {
        "framework": "Electron",
        "kind": "reference",
        "implementation": "Node.js runtime + bundled Chromium",
        "binary_size": "~80-200+ MiB (packaged app; installer ~60-120 MiB)",
        "runtime_footprint": "~120-400+ MiB RSS (multi-process Chromium)",
        "source": "https://www.electronjs.org/docs/latest/tutorial/application-distribution",
        "note": "Indicative published/community range, not measured on this host.",
    },
]


class Redactor:
    """Replaces host-specific absolute paths in all emitted strings."""

    def __init__(self) -> None:
        self.pairs: list[tuple[str, str]] = []
        home = Path.home()
        self._add(home, "~")
        try:
            self._add(home.resolve(), "~")
        except OSError:
            pass
        self._add(REPO_ROOT, "<repo>")
        try:
            self._add(REPO_ROOT.resolve(), "<repo>")
        except OSError:
            pass

    def _add(self, path: Path, replacement: str) -> None:
        text = str(path)
        if text and text not in ("/", "."):
            self.pairs.append((text, replacement))

    def add_temp(self, path: Path) -> None:
        self._add(path, "<tmp>")
        try:
            self._add(path.resolve(), "<tmp>")
        except OSError:
            pass

    def clean(self, text: str) -> str:
        out = text
        for old, new in sorted(self.pairs, key=lambda item: len(item[0]), reverse=True):
            if old:
                out = out.replace(old, new)
        for prefix in ("/" + "Users" + "/", "/" + "home" + "/"):
            out = re.sub(re.escape(prefix) + r"[^\s\"'`]+", "<home>/...", out)
        return out

    def clean_obj(self, value: Any) -> Any:
        if isinstance(value, str):
            return self.clean(value)
        if isinstance(value, list):
            return [self.clean_obj(item) for item in value]
        if isinstance(value, dict):
            return {self.clean(str(k)): self.clean_obj(v) for k, v in value.items()}
        return value


def find_blood() -> str | None:
    override = os.environ.get("BLOOD_BIN")
    candidates: list[Path] = []
    if override:
        candidates.append(Path(override))
    found = shutil.which("blood")
    if found:
        candidates.append(Path(found))
    candidates.append(Path.home() / ".blood" / "bin" / "blood")
    for candidate in candidates:
        if candidate.is_file() and os.access(candidate, os.X_OK):
            return str(candidate)
    return None


def run_command(
    args: list[str],
    *,
    cwd: Path,
    timeout: int,
    env: dict[str, str] | None = None,
) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [str(arg) for arg in args],
        cwd=str(cwd),
        capture_output=True,
        text=True,
        timeout=timeout,
        env=env,
    )


def trim_error(proc: subprocess.CompletedProcess[str], limit: int = 400) -> str:
    text = (proc.stderr or proc.stdout or "").strip()
    if not text:
        text = f"command exited with status {proc.returncode}"
    return " | ".join(line.strip() for line in text.splitlines()[:3])[:limit]


def command_string(binary: str, args: list[str]) -> str:
    return " ".join([Path(binary).name] + [str(arg) for arg in args])


def capture_text(args: list[str], timeout: int = 10) -> str | None:
    exe = shutil.which(args[0])
    if not exe:
        return None
    try:
        proc = run_command([exe] + args[1:], cwd=REPO_ROOT, timeout=timeout)
    except (OSError, subprocess.SubprocessError):
        return None
    if proc.returncode != 0:
        return None
    value = (proc.stdout or proc.stderr).strip()
    return value or None


def collect_host(blood_bin: str) -> dict[str, Any]:
    system = platform.system()
    host: dict[str, Any] = {
        "os": system,
        "os_release": platform.release(),
        "os_version": platform.version(),
        "architecture": platform.machine(),
        "cpu_count": os.cpu_count(),
        "python_version": platform.python_version(),
        "blood_version": None,
        "os_product_version": None,
        "os_build": None,
        "cpu_model": None,
        "memory_bytes": None,
    }
    try:
        proc = run_command([blood_bin, "--version"], cwd=REPO_ROOT, timeout=10)
        if proc.returncode == 0:
            lines = (proc.stdout or "").strip().splitlines()
            host["blood_version"] = lines[0].strip() if lines else None
    except (OSError, subprocess.SubprocessError):
        pass
    if system == "Darwin":
        host["os_product_version"] = capture_text(["sw_vers", "-productVersion"])
        host["os_build"] = capture_text(["sw_vers", "-buildVersion"])
        host["cpu_model"] = capture_text(["sysctl", "-n", "machdep.cpu.brand_string"])
        mem = capture_text(["sysctl", "-n", "hw.memsize"])
        if mem and mem.isdigit():
            host["memory_bytes"] = int(mem)
    elif system == "Linux":
        try:
            release = Path("/etc/os-release").read_text(encoding="utf-8", errors="replace")
            for line in release.splitlines():
                if line.startswith("PRETTY_NAME="):
                    host["os_product_version"] = line.split("=", 1)[1].strip().strip('"')
                    break
        except OSError:
            pass
        try:
            cpuinfo = Path("/proc/cpuinfo").read_text(encoding="utf-8", errors="replace")
            for line in cpuinfo.splitlines():
                if line.lower().startswith("model name"):
                    host["cpu_model"] = line.split(":", 1)[1].strip()
                    break
        except OSError:
            pass
        try:
            meminfo = Path("/proc/meminfo").read_text(encoding="utf-8", errors="replace")
            for line in meminfo.splitlines():
                if line.startswith("MemTotal:"):
                    parts = line.split()
                    if len(parts) >= 2 and parts[1].isdigit():
                        host["memory_bytes"] = int(parts[1]) * 1024
                    break
        except OSError:
            pass
    return host


def measure_binary_size(blood_bin: str, tmp_root: Path) -> dict[str, Any]:
    result: dict[str, Any] = {
        "available": False,
        "label": "measured",
        "target": "examples/hello_mac",
        "command": "blood build example_hello_mac.main --opt z --lto thin -o <tmp>/example_hello_mac",
        "raw_bytes": None,
        "stripped_bytes": None,
        "build_ms": None,
        "strip_tool": None,
        "strip_command": None,
        "error": None,
    }
    output_binary = tmp_root / "example_hello_mac"
    args = [
        blood_bin,
        "build",
        "example_hello_mac.main",
        "--opt",
        "z",
        "--lto",
        "thin",
        "-o",
        str(output_binary),
    ]
    start = time.perf_counter()
    try:
        proc = run_command(args, cwd=REPO_ROOT, timeout=300)
    except (OSError, subprocess.SubprocessError) as exc:
        result["error"] = str(exc)
        return result
    result["build_ms"] = round((time.perf_counter() - start) * 1000.0, 2)
    if proc.returncode != 0 or not output_binary.is_file():
        result["error"] = trim_error(proc)
        return result
    raw_bytes = output_binary.stat().st_size
    result["raw_bytes"] = raw_bytes
    result["available"] = True

    strip_bin = shutil.which("strip")
    if not strip_bin:
        result["error"] = "strip tool not found; stripped size unavailable"
        return result
    stripped_binary = tmp_root / "example_hello_mac.stripped"
    shutil.copy2(output_binary, stripped_binary)
    strip_args = [strip_bin]
    if platform.system() == "Linux":
        strip_args.append("--strip-all")
    strip_args.append(str(stripped_binary))
    try:
        strip_proc = run_command(strip_args, cwd=REPO_ROOT, timeout=60)
    except (OSError, subprocess.SubprocessError) as exc:
        result["error"] = f"strip failed: {exc}"
        return result
    result["strip_tool"] = Path(strip_bin).name
    result["strip_command"] = "strip"
    if platform.system() == "Linux":
        result["strip_command"] = "strip --strip-all"
    if strip_proc.returncode != 0 or not stripped_binary.is_file():
        result["error"] = f"strip failed: {trim_error(strip_proc)}"
        return result
    result["stripped_bytes"] = stripped_binary.stat().st_size
    return result


def parse_json_stdout(stdout: str) -> dict[str, Any] | None:
    text = (stdout or "").strip()
    if not text:
        return None
    try:
        parsed = json.loads(text)
    except json.JSONDecodeError:
        start = text.find("{")
        end = text.rfind("}")
        if start < 0 or end <= start:
            return None
        try:
            parsed = json.loads(text[start : end + 1])
        except json.JSONDecodeError:
            return None
    return parsed if isinstance(parsed, dict) else None


def measure_test_latency(blood_bin: str, quick: bool) -> dict[str, Any]:
    measured_runs = 1 if quick else 3
    result: dict[str, Any] = {
        "available": False,
        "label": "measured",
        "suite": "web_core",
        "command": "blood test web_core --release",
        "measured_runs": measured_runs,
        "warmup_runs": 1,
        "runs_ms": [],
        "min_ms": None,
        "median_ms": None,
        "mean_ms": None,
        "executed": None,
        "passed": None,
        "failed": None,
        "skipped": None,
        "error": None,
    }
    env = os.environ.copy()
    env["BLOOD_NO_VERDICT_CACHE"] = "1"
    args = [blood_bin, "test", "web_core", "--release", "--format=json"]
    try:
        warm = run_command(args, cwd=REPO_ROOT, timeout=240, env=env)
    except (OSError, subprocess.SubprocessError) as exc:
        result["error"] = str(exc)
        return result
    if warm.returncode != 0:
        result["error"] = trim_error(warm)
        return result

    runs_ms: list[float] = []
    last_data: dict[str, Any] | None = parse_json_stdout(warm.stdout)
    for _ in range(measured_runs):
        start = time.perf_counter()
        try:
            proc = run_command(args, cwd=REPO_ROOT, timeout=240, env=env)
        except (OSError, subprocess.SubprocessError) as exc:
            result["error"] = str(exc)
            return result
        elapsed_ms = (time.perf_counter() - start) * 1000.0
        if proc.returncode != 0:
            result["error"] = trim_error(proc)
            return result
        runs_ms.append(round(elapsed_ms, 3))
        parsed = parse_json_stdout(proc.stdout)
        if parsed:
            last_data = parsed
    result["runs_ms"] = runs_ms
    result["min_ms"] = round(min(runs_ms), 3)
    result["median_ms"] = round(statistics.median(runs_ms), 3)
    result["mean_ms"] = round(statistics.fmean(runs_ms), 3)
    if last_data:
        result["executed"] = last_data.get("executed")
        result["passed"] = last_data.get("passed")
        result["failed"] = last_data.get("failed")
        result["skipped"] = last_data.get("skipped")
    result["available"] = True
    return result


def prepare_ipc_workspace(tmp_root: Path) -> Path:
    workspace = tmp_root / "ipc_ws"
    bench_pkg = workspace / "ipc_bench"
    bench_pkg.mkdir(parents=True)
    src_core = REPO_ROOT / "web_core"
    if not src_core.is_dir():
        raise FileNotFoundError("web_core package directory is missing")
    ignore = shutil.ignore_patterns(
        "build",
        ".blood",
        "target",
        "*_tests.blood",
        "tests.blood",
        "__pycache__",
    )
    shutil.copytree(src_core, workspace / "web_core", ignore=ignore)
    (workspace / "workspace.blood").write_text(BENCH_WORKSPACE_BLOOD, encoding="utf-8")
    (bench_pkg / "package.blood").write_text(BENCH_PACKAGE_BLOOD, encoding="utf-8")
    (bench_pkg / "main.blood").write_text(BENCH_MAIN_BLOOD, encoding="utf-8")
    return workspace


def measure_ipc_microbench(blood_bin: str, tmp_root: Path, quick: bool) -> dict[str, Any]:
    samples = 2 if quick else 5
    warmup_ms = 10 if quick else 100
    min_ms = 25 if quick else 250
    result: dict[str, Any] = {
        "available": False,
        "label": "measured",
        "command": (
            f"blood bench --samples {samples} --warmup-ms {warmup_ms} "
            f"--min-ms {min_ms} --format=json"
        ),
        "workspace": "temporary workspace with copied web_core and pure-Blood ipc_bench package",
        "settings": {
            "samples": samples,
            "warmup_ms": warmup_ms,
            "min_ms": min_ms,
        },
        "benchmarks": [],
        "peak_rss_bytes": None,
        "elapsed_ms": None,
        "error": None,
    }
    try:
        workspace = prepare_ipc_workspace(tmp_root)
    except OSError as exc:
        result["error"] = str(exc)
        return result
    args = [
        blood_bin,
        "bench",
        "--samples",
        str(samples),
        "--warmup-ms",
        str(warmup_ms),
        "--min-ms",
        str(min_ms),
        "--format=json",
    ]
    start = time.perf_counter()
    try:
        proc = run_command(args, cwd=workspace, timeout=300)
    except (OSError, subprocess.SubprocessError) as exc:
        result["error"] = str(exc)
        return result
    result["elapsed_ms"] = round((time.perf_counter() - start) * 1000.0, 3)
    data = parse_json_stdout(proc.stdout)
    if data is None:
        result["error"] = trim_error(proc)
        return result
    if proc.returncode != 0 or not data.get("ok"):
        error = data.get("error") or data.get("message") or trim_error(proc)
        result["error"] = str(error)
        return result
    benchmarks = data.get("benchmarks")
    if not isinstance(benchmarks, list):
        result["error"] = "blood bench returned no benchmark list"
        return result
    peak_rss_values: list[int] = []
    for item in benchmarks:
        if not isinstance(item, dict):
            continue
        stats = item.get("stats")
        if not isinstance(stats, dict):
            continue
        name = str(item.get("name", ""))
        short_name = name.rsplit(".", 1)[-1]
        peak_rss = item.get("peak_rss_bytes")
        if isinstance(peak_rss, (int, float)):
            peak_rss_values.append(int(peak_rss))
        result["benchmarks"].append(
            {
                "name": short_name,
                "full_name": name,
                "median_ns_per_iter": round(float(stats.get("median_ns_per_iter", 0.0)), 4),
                "p95_ns_per_iter": round(float(stats.get("p95_ns_per_iter", 0.0)), 4),
                "min_ns_per_iter": round(float(stats.get("min_ns_per_iter", 0.0)), 4),
                "mean_ns_per_iter": round(float(stats.get("mean_ns_per_iter", 0.0)), 4),
                "allocs_per_iter": round(float(stats.get("allocs_per_iter", 0.0)), 4),
                "heap_bytes_per_iter": round(float(stats.get("heap_bytes_per_iter", 0.0)), 4),
                "buffer_copies_per_iter": round(float(stats.get("buffer_copies_per_iter", 0.0)), 4),
                "samples": stats.get("samples"),
                "iters_per_sample": stats.get("iters_per_sample"),
                "total_iters": stats.get("total_iters"),
                "peak_rss_bytes": peak_rss,
            }
        )
    if not result["benchmarks"]:
        result["error"] = "blood bench produced zero benchmarks"
        return result
    if peak_rss_values:
        result["peak_rss_bytes"] = max(peak_rss_values)
    result["available"] = True
    return result


def build_baselines(binary: dict[str, Any], ipc: dict[str, Any]) -> list[dict[str, Any]]:
    if binary.get("raw_bytes") is not None and binary.get("stripped_bytes") is not None:
        binary_text = (
            f"raw {format_bytes(binary['raw_bytes'])} / "
            f"stripped {format_bytes(binary['stripped_bytes'])}"
        )
    elif binary.get("raw_bytes") is not None:
        binary_text = f"raw {format_bytes(binary['raw_bytes'])} / stripped unavailable"
    else:
        binary_text = "unavailable on this run"
    if ipc.get("peak_rss_bytes") is not None:
        rss_text = f"{format_bytes(ipc['peak_rss_bytes'])} peak RSS (pure-Blood bench harness; no GUI)"
    else:
        rss_text = "unavailable on this run"
    measured_row = {
        "framework": "bloody-web",
        "kind": "measured",
        "implementation": "Blood 0.0.26 + OS WebView (WKWebView/WebKit2GTK/WebView2)",
        "binary_size": binary_text,
        "runtime_footprint": rss_text,
        "source": "measured on this host by bench/run.py",
        "note": "Only this row is measured locally; reference rows are indicative ranges.",
    }
    return [measured_row] + [dict(row) for row in REFERENCE_BASELINES]


def format_bytes(value: int | None) -> str:
    if value is None:
        return "n/a"
    number = float(value)
    for unit in ("B", "KiB", "MiB", "GiB"):
        if number < 1024.0 or unit == "GiB":
            if unit == "B":
                return f"{int(number)} B"
            return f"{number:.2f} {unit}"
        number /= 1024.0
    return f"{int(value)} B"


def render_markdown(report: dict[str, Any]) -> str:
    host = report["host"]
    binary = report["binary"]
    tests = report["tests"]
    ipc = report["ipc"]
    lines: list[str] = []
    lines.append("# bloody-web benchmark report")
    lines.append("")
    lines.append(f"- Schema: `{report['schema']}`")
    lines.append(f"- Mode: `{report['mode']}`")
    lines.append(f"- Generated (UTC): `{report['generated_at']}`")
    lines.append("")
    lines.append("## Host and toolchain")
    lines.append("")
    lines.append("| Field | Value |")
    lines.append("| --- | --- |")
    os_bits = " ".join(
        part
        for part in [
            host.get("os") or "",
            host.get("os_product_version") or host.get("os_release") or "",
            host.get("architecture") or "",
        ]
        if part
    ).strip()
    host_rows = [
        ("OS", os_bits or "unknown"),
        ("Kernel/version", host.get("os_version") or "unknown"),
        ("CPU model", host.get("cpu_model") or "unknown"),
        ("CPU count", str(host.get("cpu_count") or "unknown")),
        ("Memory", format_bytes(host.get("memory_bytes"))),
        ("Blood", host.get("blood_version") or "unknown"),
        ("Python", host.get("python_version") or "unknown"),
    ]
    for key, value in host_rows:
        lines.append(f"| {key} | {value} |")
    lines.append("")
    lines.append("## Binary size (measured)")
    lines.append("")
    lines.append(f"Build command: `{binary['command']}`")
    lines.append("")
    if binary.get("available") and binary.get("raw_bytes") is not None:
        lines.append("| Metric | Label | Bytes | Human |")
        lines.append("| --- | --- | ---: | --- |")
        lines.append(
            f"| Raw binary | measured | {binary['raw_bytes']} | {format_bytes(binary['raw_bytes'])} |"
        )
        if binary.get("stripped_bytes") is not None:
            lines.append(
                f"| Stripped binary (`{binary.get('strip_command')}`) | measured | "
                f"{binary['stripped_bytes']} | {format_bytes(binary['stripped_bytes'])} |"
            )
        else:
            lines.append(
                f"| Stripped binary | measured | n/a | {binary.get('error') or 'unavailable'} |"
            )
        if binary.get("build_ms") is not None:
            lines.append("")
            lines.append(f"Build wall time: {binary['build_ms']:.2f} ms")
        if binary.get("error") and binary.get("stripped_bytes") is not None:
            lines.append("")
            lines.append(f"Note: {binary['error']}")
    else:
        lines.append(f"Unavailable: {binary.get('error') or 'build failed'}")
    lines.append("")
    lines.append("## Pure Blood test suite latency (measured)")
    lines.append("")
    lines.append(f"Command: `{tests['command']}` (release mode, `BLOOD_NO_VERDICT_CACHE=1`)")
    lines.append("")
    if tests.get("available"):
        lines.append("| Metric | Value | Label |")
        lines.append("| --- | --- | --- |")
        lines.append(f"| Suite | `{tests['suite']}` | measured |")
        lines.append(
            f"| Tests executed / passed / failed | "
            f"{tests.get('executed')} / {tests.get('passed')} / {tests.get('failed')} | measured |"
        )
        lines.append(
            f"| Median wall latency ({tests['measured_runs']} run(s) after warmup) | "
            f"{tests['median_ms']:.3f} ms | measured |"
        )
        lines.append(f"| Min / mean wall latency | {tests['min_ms']:.3f} / {tests['mean_ms']:.3f} ms | measured |")
        lines.append(f"| Individual runs | {', '.join(f'{run:.3f} ms' for run in tests['runs_ms'])} | measured |")
    else:
        lines.append(f"Unavailable: {tests.get('error') or 'blood test failed'}")
    lines.append("")
    lines.append("## IPC microbenchmarks (measured)")
    lines.append("")
    lines.append(f"Command: `{ipc['command']}`")
    lines.append("")
    lines.append(f"Workspace: {ipc['workspace']}")
    lines.append("")
    if ipc.get("available"):
        lines.append("| Benchmark | Label | Median ns/op | p95 ns/op | Alloc/op | Heap B/op | Copies/op |")
        lines.append("| --- | --- | ---: | ---: | ---: | ---: | ---: |")
        for bench in ipc["benchmarks"]:
            lines.append(
                f"| `{bench['name']}` | measured | {bench['median_ns_per_iter']:.3f} | "
                f"{bench['p95_ns_per_iter']:.3f} | {bench['allocs_per_iter']:.2f} | "
                f"{bench['heap_bytes_per_iter']:.2f} | {bench['buffer_copies_per_iter']:.2f} |"
            )
        if ipc.get("peak_rss_bytes") is not None:
            lines.append("")
            lines.append(f"Peak RSS of benchmark harness: {format_bytes(ipc['peak_rss_bytes'])} ({ipc['peak_rss_bytes']} bytes)")
        if ipc.get("elapsed_ms") is not None:
            lines.append(f"Benchmark process wall time: {ipc['elapsed_ms']:.2f} ms")
    else:
        lines.append(f"Unavailable: {ipc.get('error') or 'blood bench failed'}")
    lines.append("")
    if report.get("baselines"):
        lines.append("## Side-by-side baselines (measured vs reference)")
        lines.append("")
        lines.append(
            "Reference rows are indicative published/community ranges and were **not** measured on this host; "
            "only the `bloody-web` row is measured by this run."
        )
        lines.append("")
        lines.append("| Framework | Label | Implementation | Binary size | Runtime footprint | Source |")
        lines.append("| --- | --- | --- | --- | --- | --- |")
        for row in report["baselines"]:
            lines.append(
                f"| {row['framework']} | {row['kind']} | {row['implementation']} | "
                f"{row['binary_size']} | {row['runtime_footprint']} | {row['source']} |"
            )
        lines.append("")
        lines.append(
            "See `bench/README.md` for methodology and why reference baselines are not a strict "
            "same-machine comparison."
        )
        lines.append("")
    return "\n".join(lines).rstrip() + "\n"


def render_text(report: dict[str, Any]) -> str:
    host = report["host"]
    binary = report["binary"]
    tests = report["tests"]
    ipc = report["ipc"]
    lines = [
        f"bloody-web benchmarks ({report['mode']} mode, {report['generated_at']})",
        f"host: {host.get('os')} {host.get('os_product_version') or host.get('os_release') or ''} "
        f"{host.get('architecture') or ''}".strip(),
        f"blood: {host.get('blood_version') or 'unknown'}",
        "",
        f"binary raw (measured): {format_bytes(binary.get('raw_bytes'))}",
        f"binary stripped (measured): {format_bytes(binary.get('stripped_bytes'))}",
        f"test suite median (measured): {tests.get('median_ms')} ms",
    ]
    if ipc.get("available"):
        for bench in ipc["benchmarks"]:
            lines.append(
                f"ipc {bench['name']} (measured): {bench['median_ns_per_iter']:.3f} ns/op, "
                f"{bench['allocs_per_iter']:.2f} alloc/op"
            )
    else:
        lines.append(f"ipc microbenchmarks: unavailable ({ipc.get('error')})")
    if report.get("baselines"):
        lines.append("")
        lines.append("baselines (measured vs reference):")
        for row in report["baselines"]:
            lines.append(
                f"  {row['framework']} [{row['kind']}]: {row['binary_size']} | {row['runtime_footprint']}"
            )
    return "\n".join(lines) + "\n"


def parse_args(argv: list[str]) -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Measure bloody-web binary size, test latency, and IPC microbenchmarks."
    )
    parser.add_argument("--json", action="store_true", help="Emit machine-readable JSON")
    parser.add_argument("--markdown", action="store_true", help="Emit Markdown report")
    parser.add_argument(
        "--quick",
        action="store_true",
        help="Fast CI mode with minimal warmup/samples and a single measured test run",
    )
    baseline_group = parser.add_mutually_exclusive_group()
    baseline_group.add_argument(
        "--baselines",
        dest="baselines",
        action="store_true",
        help="Include side-by-side measured vs reference baseline table (default)",
    )
    baseline_group.add_argument(
        "--no-baselines",
        dest="baselines",
        action="store_false",
        help="Omit side-by-side reference baseline table",
    )
    parser.set_defaults(baselines=True)
    args = parser.parse_args(argv)
    if args.json and args.markdown:
        parser.error("choose either --json or --markdown, not both")
    return args


def main(argv: list[str] | None = None) -> int:
    args = parse_args(sys.argv[1:] if argv is None else argv)
    redactor = Redactor()
    blood_bin = find_blood()
    generated_at = time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())
    mode = "quick" if args.quick else "full"

    if blood_bin is None:
        report = {
            "schema": SCHEMA,
            "mode": mode,
            "generated_at": generated_at,
            "host": None,
            "binary": {"available": False, "error": "blood binary not found in PATH or BLOOD_BIN"},
            "tests": {"available": False, "error": "blood binary not found"},
            "ipc": {"available": False, "error": "blood binary not found"},
            "baselines": [],
        }
        if args.json:
            sys.stdout.write(redactor.clean(json.dumps(report, indent=2, sort_keys=False)) + "\n")
        elif args.markdown:
            sys.stdout.write(redactor.clean(render_markdown(report)))
        else:
            sys.stdout.write(redactor.clean(render_text(report)))
        return 1

    with tempfile.TemporaryDirectory(prefix="bloody-web-bench-") as temp_name:
        tmp_root = Path(temp_name)
        redactor.add_temp(tmp_root)
        host = collect_host(blood_bin)
        binary = measure_binary_size(blood_bin, tmp_root)
        tests = measure_test_latency(blood_bin, args.quick)
        ipc = measure_ipc_microbench(blood_bin, tmp_root, args.quick)
        baselines = build_baselines(binary, ipc) if args.baselines else []

    report = {
        "schema": SCHEMA,
        "mode": mode,
        "generated_at": generated_at,
        "host": host,
        "binary": binary,
        "tests": tests,
        "ipc": ipc,
        "baselines": baselines,
    }
    report = redactor.clean_obj(report)
    if args.json:
        output = json.dumps(report, indent=2, sort_keys=False)
    elif args.markdown:
        output = render_markdown(report)
    else:
        output = render_text(report)
    sys.stdout.write(redactor.clean(output))
    if not output.endswith("\n"):
        sys.stdout.write("\n")
    return 0 if tests.get("available") and ipc.get("available") else 1


if __name__ == "__main__":
    raise SystemExit(main())
