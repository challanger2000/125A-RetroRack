#pragma once
#include "Backend.hpp"
namespace retrorack::plugin {
std::unique_ptr<Backend> createBackend();
}
