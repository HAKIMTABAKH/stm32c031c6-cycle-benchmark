import csv
import matplotlib.pyplot as plt

rows = []
with open("results.csv") as f:
    for r in csv.reader(f):
        if len(r) == 2 and not r[0].startswith(("T0", "#")):
            rows.append((r[0], int(r[1])))

scale = dict(rows)["T7_nop_x100"] / 100            # ticks per instruction
rows = [(n, c) for n, c in rows if not n.startswith("T7")]
names = [n for n, _ in rows]
instr = [round(c / scale) for _, c in rows]

colors = ["#c0392b" if "ASM" in n else "#2e6da4" for n in names]
plt.figure(figsize=(11, 6))
bars = plt.barh(names[::-1], instr[::-1], color=colors[::-1])
plt.xscale("log")
plt.xlabel("Instructions executed (Wokwi ticks / %.2f, log scale)" % scale)
plt.title("STM32C031C6 (Cortex-M0+) benchmark: C vs ARM assembly")
for b, v in zip(bars, instr[::-1]):
    plt.text(v, b.get_y() + b.get_height() / 2, f" {v}", va="center")
plt.tight_layout()
plt.savefig("benchmark.png", dpi=200)
plt.show()