// SPDX-License-Identifier: MIT
#include <ps4-kit/ime.hpp>
#include <cassert>
#include <cstring>
#include <cstdio>

static int mode, terms, loads, inits;
static ps4kit::ime::Options expectedOptions;
static std::u16string_view expectedInitial=u"Café",resultText=u"Été 🎮";
static char16_t* buffer;
int32_t sceSysmoduleLoadModule(enum OrbisSysModule) { ++loads; return 0; }
int32_t sceCommonDialogInitialize() { return 0; }
int32_t sceImeDialogInit(const OrbisImeDialogSetting* s, OrbisImeSettingsExtended*)
{
    buffer = reinterpret_cast<char16_t*>(s->inputTextBuffer);
    ++inits;
    assert(s->userId == 42 && std::u16string_view(buffer) == expectedInitial);
    assert(s->type==static_cast<OrbisImeType>(expectedOptions.type)&&
           s->enterLabel==static_cast<OrbisButtonLabel>(expectedOptions.enterLabel)&&
           s->maxTextLength==expectedOptions.maxLength);
    std::memcpy(buffer,resultText.data(),resultText.size()*sizeof(char16_t));
    buffer[resultText.size()]=0;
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
    assert(inits==7);
    // New dialog: poisoned instances stay quarantined; no reset of that state.
    Dialog typed;
    mode=0;expectedOptions={InputType::Number,EnterLabel::Go,4};resultText=u"-3.5";
    auto enter=[&](Options options,std::u16string_view initial) {
        expectedOptions=options;expectedInitial=initial;
        return typed.show(42,initial,u"Titre",[]{return false;},[&](std::u16string_view value){
            ++commits;return value==resultText;
        },options);
    };
    assert(enter(expectedOptions,u"0")==Outcome::accepted);
    const int before=inits,committed=commits;
    assert(enter({InputType::Number,EnterLabel::Go,0},u"")==Outcome::unavailable);
    assert(enter({InputType::Text,EnterLabel::Default,Options::Capacity+1},u"")==Outcome::unavailable);
    assert(enter({static_cast<InputType>(99),EnterLabel::Default,4},u"")==Outcome::unavailable);
    assert(enter({InputType::Text,static_cast<EnterLabel>(99),4},u"")==Outcome::unavailable);
    assert(enter({InputType::Number,EnterLabel::Go,3},u"-3.5")==Outcome::unavailable);
    assert(inits==before&&commits==committed);
    // A native result longer than the requested UTF-16 limit is refused.
    resultText=u"12345";
    assert(enter({InputType::Number,EnterLabel::Go,4},u"0")==Outcome::failed&&commits==committed);
    resultText=u"test";
    assert(enter({InputType::BasicLatin,EnterLabel::Search,4},u"")==Outcome::accepted);
    resultText=u"https://example.invalid/";
    assert(enter({InputType::Url,EnterLabel::Go,64},u"https://")==Outcome::accepted);
    resultText=u"test@example.invalid";
    assert(enter({InputType::Mail,EnterLabel::Send,64},u"")==Outcome::accepted);
    resultText=u"🎮";
    assert(enter({InputType::Text,EnterLabel::Default,2},u"")==Outcome::accepted);
    assert(enter({InputType::Text,EnterLabel::Default,1},u"")==Outcome::failed);
    assert(commits==committed+4&&loads==2&&inits==14&&terms==13);
    puts("IME : legacy lifecycle, typed options, UTF-16 limits, native overflow refusal PASS");

}
