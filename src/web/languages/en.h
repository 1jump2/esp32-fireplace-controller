#pragma once
#include "../template.h"

namespace Language {
namespace English {
inline const Template::Variable* variables(size_t& count) {
  static const Template::Variable entries[] = {
    {"lang.locale", "en"},
    {"lang.disconnected", "Disconnected"},
    {"lang.javascript_required", "JavaScript is required to use this interface."},
    {"lang.access", "Access"},
    {"lang.access_token", "API access token"},
    {"lang.connect", "Connect"},
    {"lang.disconnect", "Disconnect"},
    {"lang.network_warning", "Use only on a trusted isolated network. This connection is not encrypted."},
    {"lang.appliance_state", "Appliance state"},
    {"lang.transmission_warning", "Radio transmission is not confirmation of appliance operation."},
    {"lang.controls", "Controls"},
    {"lang.connect_for_commands", "Connect to load supported commands."},
    {"lang.diagnostics", "Diagnostics"},
    {"lang.refresh_diagnostics", "Refresh diagnostics"},
    {"lang.page_unavailable", "Page unavailable"}
  };
  count = sizeof(entries) / sizeof(entries[0]);
  return entries;
}
}
}
