#pragma once

#include <im3e/scene/plane.h>

#include <memory>
#include <string_view>

namespace im3e {

auto createPlane(std::string_view name) -> std::shared_ptr<IPlane>;

}  // namespace im3e
