"""Public CrossSection.decompose benchmark with complete geometry snapshots."""
import hashlib
import json
import math
import os
import random
from pathlib import Path
import statistics
import sys
import time

import manifold3d as m


def square(x, y, size=1.0, clockwise=False):
    ring = [[x, y], [x + size, y], [x + size, y + size], [x, y + size]]
    return ring[::-1] if clockwise else ring


def ring(radius, n=32, center=(0, 0), clockwise=False):
    points = [[center[0] + radius * math.cos(2 * math.pi * i / n),
               center[1] + radius * math.sin(2 * math.pi * i / n)] for i in range(n)]
    return points[::-1] if clockwise else points


def cases():
    yield 'empty', m.CrossSection()
    yield 'single_circle', m.CrossSection.circle(2, 256)
    for count in [4, 64, 512, 2048, 8192]:
        width = math.ceil(math.sqrt(count))
        polygons = [square(3 * (i % width), 3 * (i // width)) for i in range(count)]
        yield f'{count}_disjoint_squares', m.CrossSection(polygons)
    polygons = [ring(1, 32, (3 * (i % 16), 3 * (i // 16))) for i in range(256)]
    circles = m.CrossSection(polygons)
    yield '256_disjoint_circles', circles
    yield '256_circles_mirrored_translated', circles.mirror((1, 2)).rotate(23).translate((1e6, -2e6))
    clustered = [square(3 * (i % 24), 3 * (i // 24)) for i in range(512)]
    random.Random(36).shuffle(clustered)
    clustered.append(square(1e9, -1e9))
    yield '512_clustered_squares_far_outlier', m.CrossSection(clustered)
    yield '256_nested_square_rings', m.CrossSection([square(i, i, 600 - 2*i, bool(i % 2)) for i in range(256)])
    for count in [16, 64, 256, 1024, 4096]:
        width = math.ceil(math.sqrt(count))
        polygons = [square(-2, -2, 3 * width + 4)]
        polygons.extend(square(3 * (i % width), 3 * (i // width), clockwise=True)
                        for i in range(count))
        yield f'one_outer_{count}_holes', m.CrossSection(polygons)
    for count in [16, 128, 512]:
        width = math.ceil(math.sqrt(count))
        polygons = []
        for i in range(count):
            x, y = 6 * (i % width), 6 * (i // width)
            polygons.extend([square(x, y, 4), square(x + 1, y + 1, 2, True)])
        yield f'{count}_disjoint_annuli', m.CrossSection(polygons)
    yield 'nested_holes_islands', m.CrossSection([ring(22 - i, 32, clockwise=bool(i % 2))
                                                 for i in range(20)])
    u = m.CrossSection([[[-20,-20],[20,-20],[20,20],[6,20],[6,-6],[-6,-6],[-6,20],[-20,20]]])
    yield 'concave_outer_hole_island', u - m.CrossSection.circle(3, 32).translate((-12, 0)) + m.CrossSection.circle(2,32)
    for gap in [0, 1e-10, 1e-6]:
        yield f'tangent_hole_{gap}', m.CrossSection.square((20,20), True) - m.CrossSection.circle(5, 128).translate((5-gap,0))


def coords(section):
    return [p.tolist() for p in section.to_polygons()]


def digest(value):
    return hashlib.sha256(json.dumps(value, separators=(',', ':'), allow_nan=False).encode()).hexdigest()


loaded_libraries = sorted({line.split()[-1] for line in Path('/proc/self/maps').read_text().splitlines() if 'libmanifold.so' in line})
result = {'libraries': {p: hashlib.sha256(Path(p).read_bytes()).hexdigest() for p in loaded_libraries}, 'module': m.__file__, 'label': sys.argv[2], 'python': sys.version,
          'affinity': sorted(os.sched_getaffinity(0)), 'warmups': 2,
          'measurements': 9, 'cases': []}
for name, section in cases():
    before = coords(section)
    for _ in range(2):
        section.decompose()
    wall, cpu = [], []
    components = None
    for _ in range(9):
        components = None  # previous-result teardown is not charged to the next call
        c = time.thread_time_ns()
        w = time.perf_counter_ns()
        components = section.decompose()
        wall.append(time.perf_counter_ns() - w)
        cpu.append(time.thread_time_ns() - c)
    assert before == coords(section), name
    geometry = [coords(component) for component in components]
    area = [component.area() for component in components]
    result['cases'].append({'name': name, 'input_vertices': section.num_vert(),
        'input_contours': section.num_contour(), 'components': len(components),
        'wall_ns': wall, 'thread_cpu_ns': cpu, 'median_wall_ns': statistics.median(wall),
        'median_thread_cpu_ns': statistics.median(cpu), 'input_sha256': digest(before),
        'output_sha256': digest({'geometry': geometry, 'areas': area}),
        'component_polygons': geometry, 'component_areas': area, 'input_unchanged': True})
Path(sys.argv[1]).write_text(json.dumps(result, separators=(',', ':')) + '\n')
print(json.dumps({'label': sys.argv[2], 'cases': len(result['cases']), 'output': sys.argv[1]}))
