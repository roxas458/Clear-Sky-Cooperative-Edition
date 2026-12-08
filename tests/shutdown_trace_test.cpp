#include "../src/cst_shutdown_trace.hpp"
#include <stdexcept>
int main(){
    cst_shutdown::write("test shutdown phase");
    try{throw std::runtime_error("CST diagnostic test exception");}
    catch(...){cst_shutdown::exception("test C++ exception");}
    cst_shutdown::structured_exception(0xC0000005ul);
    cst_shutdown::exception_origin(reinterpret_cast<const void*>(GetModuleHandleW(nullptr)));
    cst_shutdown::write("test shutdown complete");
    return 0;
}
