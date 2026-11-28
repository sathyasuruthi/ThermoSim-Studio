#ifndef THERMOSIM_API_ROUTER_HPP
#define THERMOSIM_API_ROUTER_HPP

#include <string>

struct HttpRequest {
    std::string method;
    std::string path;
    std::string body;
};

struct HttpResponse {
    int statusCode = 200;
    std::string body;
};

class ApiRouter {
public:
    HttpResponse handle(const HttpRequest& request);
};

#endif
