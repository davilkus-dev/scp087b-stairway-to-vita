// VitaSDK hello_cpp_world sample (CC0); original behavior retained.
// https://github.com/vitasdk/samples/tree/master/hello_cpp_world
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <sstream>
#include <vector>
#include <cstdio>
#include <debugScreen.h>
#define printf psvDebugScreenPrintf

int main(int argc, char *argv[]) {
    std::stringstream output;
    std::vector<std::string> hello = { "Hello" };
    hello.push_back(",");
    hello.push_back(" C++ ");
    hello.push_back("world!");
    for (auto &s : hello) {
        output << s;
    }
    output << std::endl;
    if (psvDebugScreenInit() < 0) return 1;
    printf("%s\n", output.str().c_str());
    sceKernelDelayThread(3*1000000); // Wait for 3 seconds
    sceKernelExitProcess(0);
    return 0;
}
