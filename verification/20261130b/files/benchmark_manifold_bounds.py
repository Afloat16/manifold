import json
import os
import statistics
import sys
import time

import manifold3d as m
import numpy as np


def make_cases():
    cases = []
    for count in (32, 256, 4096, 16384):
        circle = m.CrossSection.circle(100, count)
        for axis, shift in (("x", (250, 0)), ("y", (0, -250))):
            cases.append((f"circle_{count}_disjoint_{axis}", circle, circle.translate(shift), "intersect"))
    circle = m.CrossSection.circle(100, 4096)
    ring = circle - m.CrossSection.circle(80, 2048)
    cases.append(("ring_6144_disjoint", ring, ring.translate((250, 0)), "intersect"))
    for name, shift in (("overlap", (50, 0)), ("touch", (200, 0)), ("same", (0, 0))):
        circle = m.CrossSection.circle(100, 256)
        cases.append((f"circle_256_{name}", circle, circle.translate(shift), "intersect"))
    cases.append(("ring_hole", ring, m.CrossSection.circle(50, 256), "intersect"))
    square = m.CrossSection.square((2, 2))
    for gap in (-1e-8, -1e-12, 0, 1e-12, 1e-8):
        cases.append((f"near_contact_{gap}", square, square.translate((2 + gap, 0)), "intersect"))
    circle = m.CrossSection.circle(100, 256)
    cases.append(("ordinary_union", circle, circle.translate((50, 0)), "add"))
    cases.append(("ordinary_difference", circle, circle.translate((50, 0)), "subtract"))
    return cases


def operate(a, b, op):
    if op == "intersect":
        return a ^ b
    if op == "add":
        return a + b
    return a - b


def coordinates(cs):
    return [np.asarray(poly).tolist() for poly in cs.to_polygons()]


os.sched_setaffinity(0, {8})
out = {"pid": os.getpid(), "module": m.__file__, "python": sys.executable, "affinity": [8], "cases": []}
for name, a, b, op in make_cases():
    a_before, b_before = coordinates(a), coordinates(b)
    for _ in range(2):
        operate(a, b, op)
    measured, cpu_measured = [], []
    for _ in range(11):
        start = time.perf_counter_ns()
        cpu_start = time.thread_time_ns()
        value = operate(a, b, op)
        cpu_measured.append(time.thread_time_ns() - cpu_start)
        measured.append(time.perf_counter_ns() - start)
    assert coordinates(a) == a_before and coordinates(b) == b_before
    out["cases"].append({
        "name": name,
        "op": op,
        "input_vertices": [a.num_vert(), b.num_vert()],
        "ns": measured,
        "median_ns": statistics.median(measured),
        "cpu_ns": cpu_measured,
        "median_cpu_ns": statistics.median(cpu_measured),
        "area": value.area(),
        "polygons": coordinates(value),
        "inputs_unchanged": True,
    })
with open(sys.argv[1], "w") as stream:
    json.dump(out, stream)
