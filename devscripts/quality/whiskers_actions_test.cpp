#include "ai/whiskers-actions.h"
#include <cassert>

int main() {
    // Real parity fixture argmax outputs from parity-fixtures.json.
    float a[90] = {};
    a[12] = 1.0f; assert(argmaxWhiskersLogits(a, 90) == 12);
    float b[90] = {}; b[16] = 0.5f; b[48] = 1.0f; b[10] = 0.2f;
    assert(argmaxWhiskersLogits(b, 90) == 48);
    float c[90] = {}; c[35] = 1.0f; assert(argmaxWhiskersLogits(c, 90) == 35);
    auto ground = decodeWhiskersAction(0);
    assert(ground.throttle == -1.0f && ground.pitch == 0.0f && !ground.jump);
    auto invalid = decodeWhiskersAction(-1);
    assert(invalid.actionIndex == 0);
    return 0;
}
