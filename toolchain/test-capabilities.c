// SPDX-License-Identifier: MIT
#include <ps4-kit/capabilities.h>
#include <assert.h>

static int calls;
static Ps4KitObservation observe(Ps4KitFeature feature, void *context)
{
    assert(feature == PS4_KIT_NETWORK);
    ++calls;
    Ps4KitObservation value = {*(Ps4KitAvailability *)context, -17};
    return value;
}

int main(void)
{
    for (int id = 1; id <= 3; ++id) {
        Ps4KitCapabilityV1 value = ps4_kit_query_v1((Ps4KitFeature)id, 0, 0);
        assert(value.version == 1 && value.header == PS4_KIT_AVAILABLE);
        assert(value.library == PS4_KIT_AVAILABLE && value.runtime.state == PS4_KIT_UNKNOWN);
    }
    assert(ps4_kit_query_v1((Ps4KitFeature)0, observe, 0).header == PS4_KIT_UNKNOWN);
    assert(!calls);
    for (int i = 0; i <= PS4_KIT_FAILED; ++i) {
        Ps4KitAvailability state = (Ps4KitAvailability)i;
        Ps4KitCapabilityV1 value = ps4_kit_query_v1(PS4_KIT_NETWORK, observe, &state);
        assert(value.runtime.state == state && value.runtime.native_code == -17);
        assert(calls == i + 1);
    }
    return 0;
}
