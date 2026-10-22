#pragma once

#include <memory>
#include "spdlog/spdlog.h"

namespace util {
    std::shared_ptr<spdlog::logger> get_logger();
}
