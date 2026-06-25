#pragma once
#include <string>
#include <functional>
namespace httplib {
struct Request  { std::string body; std::string get_param_value(const char*) const {return{};} };
struct Response { void set_content(const std::string&, const std::string&){} };
struct Server   {
    void Post(const std::string&, std::function<void(const Request&, Response&)>){}
    bool listen(const char*, int){ return true; }
};
struct Client   {
    Client(const char*, int){}
    struct Result { int status=0; std::string body; operator bool(){return status==200;} };
    Result Post(const char*, const std::string&, const char*){ return {}; }
};
}
