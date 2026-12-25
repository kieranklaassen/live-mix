// Iron Desk: a strip, a group or the sum of a desk of class A transistors
// between two pieces of iron.

#include "../devices/iron-desk/iron_desk.h"
#include "support/test_kit.h"

using namespace livemix;
using namespace testkit;

int main() {
  static IronDesk device;
  Conformance spec;
  spec.name = "iron-desk";
  spec.num_params = iron_desk::kNumParams;
  spec.mins = iron_desk::kParamMin;
  spec.maxs = iron_desk::kParamMax;
  spec.defaults = iron_desk::kParamDefault;
  spec.tail_seconds = 8.0f;
  spec.max_peak = 8.0f;
  check_effect(device, spec, 48000.0f);
  return finish("iron-desk");
}
