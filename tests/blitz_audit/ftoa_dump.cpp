// Reads 32-bit float patterns (hex, one per line) on stdin and prints Blitz's ftoa of each (blitz_ref.h, CRT MODEL).
#include "blitz_ref.h"
int main() {
    unsigned w;
    while (scanf("%x", &w) == 1) {
        float f;
        memcpy(&f, &w, 4);
        printf("%s\n", ref::ftoa(f).c_str());
    }
}
