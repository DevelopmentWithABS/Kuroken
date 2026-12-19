#pragma once
#include "Controller.h"

// A stationary training partner. The fighter still receives hits and can be moved by them.
class IdleController final : public Controller {
public:
    Input poll(const Fighter&, const Fighter&) override { return {}; }
};
