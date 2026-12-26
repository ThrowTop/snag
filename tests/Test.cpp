// Everything but the window. Prints what failed.

#include "Test.h"

int main() {
    testDraw();
    testOutput();
    testRead();
    testSettings();
    testUi();
    std::puts(failures ? "FAILED" : "tests: passed");
    return failures ? 1 : 0;
}
