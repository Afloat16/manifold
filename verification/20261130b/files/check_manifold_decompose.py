import hashlib
import json
import sys

import manifold3d as m
import numpy as np

rng = np.random.default_rng(113019)
results = []
for case in range(250):
    angles = np.arange(64) * np.pi / 32
    radii = np.full(64, 100.0)
    if case % 3 == 1:
        radii = rng.uniform(50, 100, 64)
    outer = m.CrossSection([np.c_[np.cos(angles), np.sin(angles)] * radii[:, None]])
    pieces = []
    for _ in range(int(rng.integers(1, 9))):
        radius = float(rng.uniform(2, 22))
        position = rng.uniform(-75, 75, 2)
        pieces.append(m.CrossSection.circle(radius, int(rng.integers(5, 65))).translate(position))
    cutouts = m.CrossSection.batch_boolean(pieces, m.OpType.Add)
    section = outer - cutouts
    if case % 4 == 0:
        section = section + m.CrossSection.circle(5, 32).translate((150, 0))
    scale = (1e-5, 1.0, 1e5)[case % 3]
    section = section.rotate(float(rng.uniform(-180, 180))).scale((scale, 0.5 * scale))
    if case % 2:
        section = section.mirror((1, 2))
    section = section.translate((3000 * scale, -2000 * scale))
    before = [p.tolist() for p in section.to_polygons()]
    components = section.decompose()
    polygons = [[p.tolist() for p in c.to_polygons()] for c in components]
    assert before == [p.tolist() for p in section.to_polygons()]
    assert sum(c.num_contour() for c in components) == section.num_contour()
    assert sum(c.num_vert() for c in components) == section.num_vert()
    results.append({
        "case": case, "area": section.area(),
        "components": len(components),
        "sha256": hashlib.sha256(json.dumps(polygons).encode()).hexdigest(),
    })
with open(sys.argv[1], "w") as stream:
    json.dump(results, stream, indent=2)
