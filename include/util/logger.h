#pragma once

#include "spdlog/spdlog.h"
#include <memory>

namespace util
{
std::shared_ptr<spdlog::logger> get_logger();
}
