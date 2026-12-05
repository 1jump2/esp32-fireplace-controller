#pragma once
#include "config.h"
#include "credentials.h"
namespace Provisioning {
enum class Status { Unconfigured, Complete, StorageError };
Status status();
bool requestRecovery();
bool complete(const Config& config, const Credentials& credentials);
bool begin(const Config& config, const Credentials& credentials);
void tick();
}
