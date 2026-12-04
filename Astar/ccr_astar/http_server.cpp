#include "http_server.h"
#include "httplib.h"

#include <iostream>

void startHttpServer() {
    httplib::Server server;
    // Serve files inside ./out
    server.set_mount_point("/", "./out");
    // Default page
    server.Get("/", [](const httplib::Request& req, httplib::Response& res) 
    {
        res.set_redirect("/astar_route.html");
    });
    std::cout << "\nHTTP Server started!\n";
    std::cout << "Open: http://localhost:8080\n";
    if (!server.listen("127.0.0.1", 8080)) 
    {
        std::cerr << "HTTP Server failed!\n";
    }
}