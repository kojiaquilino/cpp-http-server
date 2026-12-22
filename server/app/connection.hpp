#pragma once

#include "http/router.hpp"
#include "net/socket.hpp"

/// Receives, dispatches and responds to at most one HTTP request.
/// The caller retains ownership of the connection socket.
void handle_connection(const Socket& connection, const Router& router);
