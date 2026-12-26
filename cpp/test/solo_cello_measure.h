#pragma once

#include "../devices/solo-cello/solo_cello.h"

namespace bowed_measure {
using Played = livemix::SoloCello;
}

#include "bowed_edges.h"
#include "bowed_hands.h"

namespace solo_cello_measure {
using namespace bowed_measure;
using livemix::solo_cello::kNumParams;
using livemix::solo_cello::kParamDefault;
using livemix::solo_cello::kParamMax;
using livemix::solo_cello::kParamMin;
inline Played& cello = player;
}  // namespace solo_cello_measure
