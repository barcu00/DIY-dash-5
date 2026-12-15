#pragma once

#include <cstddef>

#include "ecu/can_profile.h"

class CanProfileRegistry {
public:
    static std::size_t count();
    static const CanProfile* at(std::size_t index);
    static const CanProfile* find(const char* id);
    // The user-defined profile (id "custom"), listed after the built-in
    // ones while set. The caller keeps it alive; nullptr removes it.
    static void setCustom(const CanProfile* profile);
    static const CanProfile* custom();
};
