#include "engine/engine.hpp"

namespace eng {

Entity& Scene::add(const Entity& e) {
  entities.push_back(e);
  return entities.back();
}

void Scene::clear() { entities.clear(); }

}  // namespace eng
