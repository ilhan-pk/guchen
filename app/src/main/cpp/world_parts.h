#pragma once

#include "world_builder.h"

namespace guchen {

void buildLandmarks(Builder& b, std::vector<CircleCollider>& colliders);
void buildScenery(Builder& b, std::vector<CircleCollider>& colliders);

}  // namespace guchen
