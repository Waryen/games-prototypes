#include "eng/scene.hpp"

namespace eng {

Matrix Entity::xform() const {
  return MatrixMultiply(MatrixMultiply(MatrixScale(scale.x, scale.y, scale.z), MatrixRotateY(yaw)),
                        MatrixTranslate(pos.x, pos.y, pos.z));
}

Entity& Scene::add(Entity e) {
  items_.push_back(std::move(e));
  return items_.back();
}

Entity* Scene::find(const std::string& name) {
  for (Entity& e : items_)
    if (e.name == name) return &e;
  return nullptr;
}

void Scene::update(float dt) {
  time_ += dt;
  for (Entity& e : items_)
    if (e.update) e.update(e, dt, time_);
}

void Scene::draw(Renderer& r, const Camera3D& cam, float viewDistance) const {
  Vector3 f = Vector3Normalize(cam.target - cam.position);
  for (int pass = 0; pass < 2; pass++)  // opaque first
    for (const Entity& e : items_) {
      if (!e.visible || (e.params.blend != Blend::Opaque) != (pass == 1)) continue;
      Vector3 c = e.pos + e.cullCenter;
      if (e.cullRadius > 0) {
        Vector3 d = c - cam.position;
        float along = Vector3DotProduct(d, f);
        if (along < -e.cullRadius || Vector3Length(d) - e.cullRadius > viewDistance) continue;
        float side = std::sqrt(std::fmax(0.0f, Vector3DotProduct(d, d) - along * along));
        if (side > along * 0.95f + e.cullRadius * 1.5f) continue;  // wide cone around the view axis
      }
      if (e.lowCameraOnly && cam.position.y > c.y) continue;
      if (e.params.shade == Shade::Lit) r.lightObject(c);
      r.draw(e.mesh, e.tex, e.xform(), e.params);
    }
}

}  // namespace eng
