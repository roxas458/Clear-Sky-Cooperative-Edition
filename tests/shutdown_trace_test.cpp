#include "../src/csce_shutdown_trace.hpp"
#include <stdexcept>
int main(){
    csce_shutdown::write("test shutdown phase");
    try{throw std::runtime_error("CST diagnostic test exception");}
    catch(...){csce_shutdown::exception("test C++ exception");}
    csce_shutdown::structured_exception(0xC0000005ul);
    csce_shutdown::exception_origin(reinterpret_cast<const void*>(GetModuleHandleW(nullptr)));
    csce_shutdown::write("test shutdown complete");
    return 0;
}
