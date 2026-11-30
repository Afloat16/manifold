#include <cmath>
#include <iostream>
#include <iomanip>
#include "manifold/manifold.h"
using namespace manifold;
int main() {
 std::cout<<std::setprecision(17);
 const auto cube=Manifold::Cube().SetProperties(3,[](double* p,vec3 v,const double*){p[0]=v.x;p[1]=v.y;p[2]=v.z;});
 for(int n:{1,2,3}){
  std::vector<Manifold> parts;
  for(int i=0;i<n;++i)parts.push_back(cube.Translate({3.0*i,0,0}));
  auto shape=Manifold::BatchBoolean(parts,OpType::Add);
  auto mesh=shape.GetMeshGL64();
  double err=0; auto refined=shape.Refine(3); auto out=refined.GetMeshGL64();
  for(unsigned i=0;i<out.NumVert();++i){auto v=out.GetVertPos(i); auto p=out.vertProperties.data()+i*out.numProp;err=std::max(err,std::abs(v.y-p[4]));err=std::max(err,std::abs(v.z-p[5]));}
  std::cout<<"parts "<<n<<" tangent scalars "<<mesh.halfedgeTangent.size()<<" triangles "<<refined.NumTri()<<" status "<<int(refined.Status())<<" position/property y-z error "<<err<<'\n';
 }
}
