#pragma once
#include "config.h"
#include "credentials.h"
namespace Settings {
enum class Result { Saved, Invalid, StorageError };
Result save(const Config& config, const Credentials& credentials);
}
