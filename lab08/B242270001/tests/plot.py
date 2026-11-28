#!/usr/bin/env python3
"""data/bench.tsv -> docs/revoke_all.png (Даалгавар 3.2 зураг)."""
import csv
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402

src = sys.argv[1] if len(sys.argv) > 1 else "data/bench.tsv"
dst = sys.argv[2] if len(sys.argv) > 2 else "docs/revoke_all.png"

rows = list(csv.DictReader(open(src, encoding="utf-8"), delimiter="\t"))


def series(mode, op):
    pts = sorted((int(r["n"]), float(r["avg_ns"]) / 1000)
                 for r in rows if r["mode"] == mode and r["op"] == op)
    return [p[0] for p in pts], [p[1] for p in pts]


fig, axes = plt.subplots(1, 2, figsize=(11, 4.2))
ax = axes[0]
for mode, color in (("acl", "#d1495b"), ("cap", "#00798c")):
    x, y = series(mode, "revoke-all")
    ax.plot(x, y, "o-", color=color, label=f"{mode} revoke-all")
ax.set_xlabel("n = m")
ax.set_ylabel("дундаж хугацаа (µs)")
ax.set_title("revoke-all: ACL O(m+E) vs capability O(K)")
ax.grid(alpha=.3)
ax.legend()

ax = axes[1]
for (mode, op), style in {("acl", "revoke-all"): "o-", ("acl", "list"): "s--",
                          ("acl", "check"): "^:", ("cap", "revoke-all"): "o-",
                          ("cap", "list"): "s--", ("cap", "check"): "^:"}.items():
    x, y = series(mode, op)
    ax.loglog(x, y, style, color="#d1495b" if mode == "acl" else "#00798c",
              label=f"{mode} {op}")
ax.set_xlabel("n = m (log)")
ax.set_ylabel("µs (log)")
ax.set_title("Бүх үйлдэл, log-log")
ax.grid(alpha=.3, which="both")
ax.legend(fontsize=8, ncol=2)

fig.tight_layout()
fig.savefig(dst, dpi=130)
print("->", dst)
