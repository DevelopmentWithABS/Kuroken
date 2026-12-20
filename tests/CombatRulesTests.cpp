#include "CombatRules.h"
#include <cstdlib>
#include <iostream>

namespace {
void require(bool condition, const char* message) {
    if (!condition) { std::cerr << message << '\n'; std::exit(1); }
}
}

int main() {
    using B = ChainButton;
    for (const auto& route : kChainRoutes) {
        CombatChain chain;
        chain.begin(route.buttons[0]);
        for (std::size_t i = 1; i < route.buttons.size(); ++i) {
            require(chain.accepts(route.fighter, route.buttons[i]), "route rejected");
            require(chain.append(route.fighter, route.buttons[i]), "append failed");
        }
        require(chain.size() == 4, "wrong completed length");
        require(!chain.append(route.fighter, B::Punch), "route exceeded maximum");
        chain.clear();
        require(chain.size() == 0 && !chain.accepts(route.fighter, B::Punch), "clear failed");
    }
    CombatChain chain;
    chain.begin(B::Punch);
    require(!chain.accepts("AKARI", B::Kick), "invalid branch accepted");
    require(!chain.accepts("UNKNOWN", B::Punch), "unknown fighter accepted");
    require(!CombatChain::cancelWindow(.7f, false), "whiff or block cancelled");
    require(!CombatChain::cancelWindow(.54f, true), "early cancel accepted");
    require(CombatChain::cancelWindow(.55f, true), "start boundary rejected");
    require(CombatChain::cancelWindow(.94f, true), "end boundary rejected");
    require(!CombatChain::cancelWindow(.95f, true), "late cancel accepted");
    std::cout << "Combat rules passed\n";
}
