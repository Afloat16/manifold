#define main benchmark_main
#include "benchmark_manifold_compose.cpp"
#undef main

int main() {
  const auto sphere = Manifold::Sphere(1, {12}).CalculateNormals(180).SmoothByNormals();
  const auto transformed = sphere.Scale({-1, 2, 3}).Rotate(12, 23, 34).Translate({8, 0, 0});
  const auto cube = Manifold::Cube().Translate({-5, 0, 0});
  auto explicitMesh = Manifold::Cube().GetMeshGL64();
  explicitMesh.halfedgeTangent.resize(4 * explicitMesh.triVerts.size(), 0);
  const auto explicitZero = Manifold(explicitMesh);
  const std::vector<std::pair<std::string, std::vector<Manifold>>> cases = {
      {"mixed_pending", {sphere, cube, transformed}},
      {"smooth_pending", {sphere, transformed}},
      {"explicit_zero", {explicitZero, explicitZero.Translate({3, 0, 0}), cube}},
  };
  std::cout << std::setprecision(17) << "[\n";
  bool first = true;
  for (const auto& c : cases) {
    const auto result = Manifold::BatchBoolean(c.second, OpType::Add);
    for (const auto& operation : {std::string("union"), std::string("refine3"), std::string("refine_length")}) {
      const auto shape = operation == "union" ? result : operation == "refine3"
          ? result.Refine(3) : result.RefineToLength(0.25);
      if (shape.Status() != Manifold::Error::NoError) return 2;
      const auto mesh = shape.GetMeshGL64();
      if (!first) std::cout << ",\n";
      first = false;
      std::cout << "{\"name\":\"" << c.first << "_" << operation
                << "\",\"geometry_hash\":\"" << GeometryHash(mesh)
                << "\",\"tangent_hash\":\"" << TangentHash(mesh)
                << "\",\"triangles\":" << mesh.NumTri()
                << ",\"vertices\":" << mesh.NumVert()
                << ",\"volume\":" << shape.Volume()
                << ",\"area\":" << shape.SurfaceArea() << '}';
    }
  }
  std::cout << "\n]\n";
}
