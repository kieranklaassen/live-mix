#pragma once

#include "../devices/solo-cello/solo_cello.h"

namespace bowed_measure {
using Played = livemix::SoloCello;
}

#include "bowed_measure.h"

namespace solo_cello_measure {
using namespace bowed_measure;
inline Played& cello = player;
}  // namespace solo_cello_measure
