import json
import os
import statistics
import sys
import time

import manifold3d as m
import numpy as np


def make_cases():
    hole = m.CrossSection.circle(25, 128)
    grid = [hole.translate((x, y)) for x in (-400, -200, 0, 200, 400)
            for y in (-400, -200, 0, 200, 400)]
    holes = m.CrossSection.batch_boolean(grid, m.OpType.Add)
    cases = []
    for vertices in (256, 1024, 4096):
        plate = m.CrossSection.circle(1000, vertices) - holes
        cases.append((f"plate_{vertices}_25_holes_128", plate))
    plate = cases[-1][1]
    cases.append(("plate_transformed", plate.rotate(23).mirror((1, 2)).translate((1e6, -2e6))))
    cases.append(("plate_scaled_small", plate.scale((1e-5, 1e-5))))
    cases.append(("one_small_hole", m.CrossSection.circle(1000, 4096) - hole))
    circle = m.CrossSection.circle(100, 1024)
    cases.append(("close_concentric_ring", circle - m.CrossSection.circle(90, 256)))
    nested = m.CrossSection()
    for r in range(100, 0, -10):
        ring = m.CrossSection.circle(r, 128)
        nested = nested + ring if r % 20 == 0 else nested - ring
    cases.append(("nested_holes_and_islands", nested))
    u = m.CrossSection([[(-20, -20), (20, -20), (20, 20), (6, 20),
                        (6, -6), (-6, -6), (-6, 20), (-20, 20)]])
    cases.append(("concave_with_separate_island", u - m.CrossSection.circle(4, 128).translate((-12, 0))
                  + m.CrossSection.circle(2, 128)))
    angles = np.arange(64) * np.pi / 32
    radii = np.resize([100, 80], 64)
    star = m.CrossSection([np.c_[np.cos(angles), np.sin(angles)] * radii[:, None]])
    small_holes = m.CrossSection.batch_boolean([
        m.CrossSection.circle(5, 128).translate((x, y))
        for x in (-30, 0, 30) for y in (-30, 0, 30)], m.OpType.Add)
    cases.append(("concave_star_with_9_holes", star - small_holes))
    square = m.CrossSection.square((20, 20), True)
    for gap in (0, 1e-10, 1e-6):
        cases.append((f"boundary_gap_{gap}", square - m.CrossSection.circle(5, 128).translate((5 - gap, 0))))
    cases.append(("disconnected_circles", holes))
    cases.append(("single_contour", circle))
    cases.append(("four_vertex_hole", circle - m.CrossSection.square((40, 40), True)))
    return cases


def coordinates(section):
    return [np.asarray(polygon).tolist() for polygon in section.to_polygons()]


os.sched_setaffinity(0, {8})
result = {"pid": os.getpid(), "module": m.__file__, "python": sys.executable,
          "affinity": [8], "cases": []}
for name, section in make_cases():
    before = coordinates(section)
    for _ in range(2):
        section.decompose()
    times, cpu_times = [], []
    for _ in range(11):
        start = time.perf_counter_ns()
        cpu_start = time.thread_time_ns()
        components = section.decompose()
        cpu_times.append(time.thread_time_ns() - cpu_start)
        times.append(time.perf_counter_ns() - start)
    assert coordinates(section) == before
    result["cases"].append({
        "name": name, "input_vertices": section.num_vert(),
        "input_contours": section.num_contour(), "ns": times,
        "median_ns": statistics.median(times), "cpu_ns": cpu_times,
        "median_cpu_ns": statistics.median(cpu_times),
        "component_areas": [component.area() for component in components],
        "component_polygons": [coordinates(component) for component in components],
        "inputs_unchanged": True,
    })
with open(sys.argv[1], "w") as stream:
    json.dump(result, stream)
