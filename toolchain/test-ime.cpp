// SPDX-License-Identifier: MIT
#include <ps4-kit/ime.hpp>
#include <cassert>
#include <cstring>

static int mode, terms, loads;
static char16_t* buffer;
int32_t sceSysmoduleLoadModule(enum OrbisSysModule) { ++loads; return 0; }
int32_t sceCommonDialogInitialize() { return 0; }
int32_t sceImeDialogInit(const OrbisImeDialogSetting* s, OrbisImeSettingsExtended*)
{
    buffer = reinterpret_cast<char16_t*>(s->inputTextBuffer);
    assert(s->userId == 42 && std::u16string_view(buffer) == u"Café");
    std::memcpy(buffer, u"Été 🎮", sizeof u"Été 🎮");
    return mode == 1 ? -1 : 0;
}
OrbisDialogStatus sceImeDialogGetStatus()
{
    return mode == 2 ? ORBIS_DIALOG_STATUS_RUNNING : ORBIS_DIALOG_STATUS_STOPPED;
}
int32_t sceImeDialogGetResult(OrbisDialogResult* r)
{
    r->endstatus = mode == 3 ? ORBIS_DIALOG_CANCEL :
                   mode == 4 ? ORBIS_DIALOG_ABORD : ORBIS_DIALOG_OK;
    return mode == 5 ? -1 : 0;
}
int32_t sceImeDialogTerm() { ++terms; return mode == 6 ? -1 : 0; }

int main()
{
    using namespace ps4kit::ime;
    Dialog dialog;
    int commits = 0;
    auto run = [&] {
        return dialog.show(42, u"Café", u"Titre", [] { return false; },
                           [&](std::u16string_view value) {
                               ++commits;
                               return value == u"Été 🎮";
                           });
    };
    constexpr Outcome expected[] = {Outcome::accepted, Outcome::unavailable, Outcome::failed,
                                    Outcome::cancelled, Outcome::cancelled, Outcome::failed,
                                    Outcome::failed, Outcome::failed};
    for (auto outcome : expected)
    {
        assert(run() == outcome);
        ++mode;
    }
    assert(commits == 1 && terms == 6 && loads == 1);
}
