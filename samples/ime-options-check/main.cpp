// SPDX-License-Identifier: MIT
#include <ps4-kit/ime.hpp>
#include <orbis/UserService.h>
#include <orbis/libkernel.h>
#include <chrono>
#include <cstdio>
#include <unistd.h>
#ifndef BUILD_ID
#error BUILD_ID required
#endif

int main()
{
    using namespace ps4kit::ime;
    static Dialog dialog;
    int32_t user;
    sceKernelDebugOutText(0,"IME OPTIONS BEGIN build=" BUILD_ID "\n");
    const int init=sceUserServiceInitialize(nullptr);
    const int queried=sceUserServiceGetInitialUser(&user);
    if(init||queried) {
        char line[96];
        snprintf(line,sizeof line,"IME OPTIONS user-service init=%08x query=%08x\n",
                 static_cast<unsigned>(init),static_cast<unsigned>(queried));
        sceKernelDebugOutText(0,line);
    }
    // A caller can already own UserService. The successful user query is
    // authoritative for the dialog; its identifier is never logged.
    if(queried!=0) {
        sceKernelDebugOutText(0,"IME OPTIONS END valid=0\n");
        return 1;
    }
    struct Case {
        const char *name;
        Options options;
        const char16_t *initial,*title,*expected;
    };
    const Case cases[]={
        {"number",{InputType::Number,EnterLabel::Default,16},u"0",u"Saisir -3.5 puis valider",u"-3.5"},
        {"url",{InputType::Url,EnterLabel::Go,64},u"https://",u"Saisir example.invalid/ après https://",u"https://example.invalid/"},
        {"search",{InputType::Text,EnterLabel::Search,16},u"",u"Saisir Test puis valider",u"Test"}
    };
    bool all=true;
    for(const auto &item:cases) {
        bool match=false;
        const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(90);
        const auto result=dialog.show(user,item.initial,item.title,[&]{
            usleep(16000);
            return std::chrono::steady_clock::now()<deadline;
        },[&](std::u16string_view text){match=text==item.expected;return true;},item.options);
        char line[128];
        snprintf(line,sizeof line,"IME OPTIONS %s outcome=%d match=%d init=%08x\n",item.name,
                 static_cast<int>(result),match,static_cast<unsigned>(dialog.lastInit()));
        sceKernelDebugOutText(0,line);
        all=all&&result==Outcome::accepted&&match;
        // A cancelled entry is informative. A native failure may leave
        // the dialog unavailable: never reopen it repeatedly.
        if(result==Outcome::failed||result==Outcome::unavailable)break;
    }
    sceKernelDebugOutText(0,all?"IME OPTIONS END valid=1\n":"IME OPTIONS END valid=0\n");
    return all?0:1;
}
