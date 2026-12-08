# Multi-module API latency audit

Run from the repository root:

```powershell
.\compiler\build\ulang++.exe run .\examples\log_audit_multi\main.upp
```

The application parses a CSV sample, computes latency statistics and a 95% confidence interval, then emits JSON with a SHA-256 digest and a Base64 copy.

The three application modules divide input parsing, statistics, and report generation. Together they use ten libraries: `std.csv`, `std.string`, `std.statistics`, `std.math`, `std.json`, `std.datetime`, `std.crypto`, `std.base64`, `std.path`, and `std.time`.

`ulang.pkg` lets `ulang-lib` recognize this directory as a multi-module package.
