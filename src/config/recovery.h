#pragma once
#include "config.h"
namespace Recovery {
enum class Result { NotRequested, Requested, StorageError };
Result checkAtBoot(const Config& config);
}
