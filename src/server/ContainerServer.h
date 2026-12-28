#pragma once

namespace jades::server {

/// Registers server-side container-request handling and cleanup listeners.
/// This module is present in the dedicated server build and in the client
/// build's integrated-server host path. It never includes or calls HUD code.
void enableContainerServer();
void disableContainerServer();

} // namespace jades::server
