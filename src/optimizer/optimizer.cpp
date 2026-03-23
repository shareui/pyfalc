#include "optimizer.hpp"

namespace falc {

void Optimizer::run(Program& prog) {
    inlineStatics(prog);
    foldConstants(prog);
    expandRecur(prog);
}

}
