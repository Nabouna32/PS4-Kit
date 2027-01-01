// SPDX-License-Identifier: MIT
#include <cassert>
#include <string>
#include <tdebuglistener.h>

// Utiliser le listener fourni par TagLib, pas un double de ce listener.
namespace TagLib { extern DebugListener *debugListener; }
static std::string captured;
extern "C" void test_taglib_trace(const char *text) { captured += text; }

struct Listener final : TagLib::DebugListener {
    std::string message;
    void printMessage(const TagLib::String &msg) override {
        message = msg.to8Bit(true);
    }
};

int main()
{
    const TagLib::String message("TagLib: message 100% %s\n");
    TagLib::setDebugListener(nullptr);
    TagLib::debugListener->printMessage(message);
#ifdef TEST_RELEASE
    assert(captured.empty());
#else
    assert(captured == "TagLib: message 100% %s\n");
#endif
    Listener custom;
    TagLib::setDebugListener(&custom);
    TagLib::debugListener->printMessage(message);
    assert(custom.message == message.to8Bit(true));
    TagLib::setDebugListener(nullptr);
    TagLib::debugListener->printMessage(message);
#ifdef TEST_RELEASE
    assert(captured.empty());
#else
    assert(captured == "TagLib: message 100% %s\nTagLib: message 100% %s\n");
#endif
}
