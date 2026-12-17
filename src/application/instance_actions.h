#pragma once

#include "domain/instance.h"

namespace coredeck::instanceActions {

[[nodiscard]] constexpr bool canStart(InstanceState state) noexcept {
    return state == InstanceState::Stopped || state == InstanceState::Failed;
}

[[nodiscard]] constexpr bool canStop(InstanceState state) noexcept {
    return state == InstanceState::Running || state == InstanceState::Starting;
}

[[nodiscard]] constexpr bool canRestart(InstanceState state) noexcept {
    return state == InstanceState::Running ||
           state == InstanceState::Stopped ||
           state == InstanceState::Failed;
}

} // namespace coredeck::instanceActions
