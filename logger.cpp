#include <cstddef>
#include <filesystem>
#include <iostream>
#include <string>

#include "spdlog/async.h"
#include "spdlog/sinks/rotating_file_sink.h"
#include "spdlog/spdlog.h"

#include "util/logger.h"

using namespace std;
using namespace spdlog;

namespace fs = std::filesystem;

namespace util
{
const std::size_t MAX_LOG_FILE_SIZE = 10 * 1024 * 1024;
const std::size_t MAX_LOG_FILES = 24;

std::shared_ptr<spdlog::logger> logger = nullptr;

std::shared_ptr<spdlog::logger> get_logger()
{
    if (!logger)
    {
        try
        {
            // Ensure the 'logs' directory exists inside /tmp/kvstore
            fs::path log_dir_path =
                fs::temp_directory_path() / "kvstore" / "logs";
            if (!fs::exists(log_dir_path))
            {
                fs::create_directories(log_dir_path);
            }

            // Write to rotating file sink with a max size and a max number of
            // rotated files
            fs::path log_file_path = log_dir_path / "kvstore.log";
            auto rotating_sink =
                std::make_shared<spdlog::sinks::rotating_file_sink_mt>(
                    log_file_path.string(), MAX_LOG_FILE_SIZE, MAX_LOG_FILES);

            // Initialize the thread pool for asynchronous logging
            spdlog::init_thread_pool(10000, 1);

            // Create an asynchronous logger with the rotating sink
            static auto logger = std::make_shared<spdlog::async_logger>(
                "async_file_logger", rotating_sink, spdlog::thread_pool(),
                spdlog::async_overflow_policy::block);
            logger->set_level(spdlog::level::debug);
            logger->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%t] [%l] %v");

            spdlog::drop_all();

            return logger;
        }
        catch (const std::exception& ex)
        {
            std::cout << "Log initialization failed: " << ex.what()
                      << std::endl;
        }
        return nullptr;
    }
    else
    {
        return logger;
    }
}
} // namespace util