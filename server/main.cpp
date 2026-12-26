#include "app/connection.hpp"
#include "app/routes/general.hpp"
#include "app/routes/image.hpp"
#include "http/router.hpp"
#include "net/network.hpp"
#include "net/network_runtime.hpp"

#include <iostream>

int main() {
    try {
        const NetworkRuntime runtime;

        // Add routes here
        Router router;
        routes::register_general_routes(router);
        routes::register_image_routes(router);

        Socket listener = create_and_bind_listener_socket_to("127.0.0.1", 8080);
        start_listener(listener);
        std::cout << "Listening on 127.0.0.1:8080.\n";

        // Handle one request per connection. The socket closes at the end of the iteration.
        while (true) {
            Socket connection = accept_incoming_connection(listener);
            handle_connection(connection, router);
        }
    } catch (const std::exception& error) {
        std::cerr << "Encountered an error: " << error.what() << '\n';
        return 1;
    }
}
