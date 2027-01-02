// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <chrono>
#include <thread>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <orbis/ImeDialog.h>
#include <orbis/Sysmodule.h>
#include <orbis/CommonDialog.h>

namespace ps4kit::ime
{
enum class Outcome { unavailable, accepted, cancelled, failed };

// Map only the native values declared by the SDK. No undocumented
// keyboard behavior is inferred from those names.
enum class InputType : uint32_t {
    Text=ORBIS_TYPE_DEFAULT, BasicLatin=ORBIS_TYPE_BASIC_LATIN,
    Url=ORBIS_TYPE_TYPE_URL, Mail=ORBIS_TYPE_MAIL, Number=ORBIS_TYPE_NUMBER
};
enum class EnterLabel : uint32_t {
    Default=ORBIS_BUTTON_LABEL_DEFAULT, Send=ORBIS_BUTTON_LABEL_SEND,
    Search=ORBIS_BUTTON_LABEL_SEARCH, Go=ORBIS_BUTTON_LABEL_GO
};
struct Options
{
    static constexpr uint32_t Capacity=2048;
    InputType type=InputType::Text;
    EnterLabel enterLabel=EnterLabel::Default;
    uint32_t maxLength=Capacity; // UTF-16 code units, excluding terminator.

    constexpr bool valid() const
    {
        switch(type)
        {
        case InputType::Text: case InputType::BasicLatin: case InputType::Url:
        case InputType::Mail: case InputType::Number: break;
        default: return false;
        }
        switch(enterLabel)
        {
        case EnterLabel::Default: case EnterLabel::Send:
        case EnterLabel::Search: case EnterLabel::Go: break;
        default: return false;
        }
        return maxLength>0 && maxLength<=Capacity;
    }
};

// One session per process. Call on the UI thread after user service startup.
// Storage must survive the application if termination fails.
class Dialog
{
public:
    Dialog() = default;
    Dialog(const Dialog&) = delete;
    Dialog& operator=(const Dialog&) = delete;

    int lastInit() const { return initCode_; }

    template<class Pump, class Commit>
    Outcome show(int32_t user, std::u16string_view initial, std::u16string_view title,
                 Pump pump, Commit commit, Options options={})
    {
        if (busy_ || poisoned_)
            return Outcome::failed;
        if (!options.valid() || initial.size() > options.maxLength || title.size() > 64 ||
            initial.find(u'\0') != initial.npos || title.find(u'\0') != title.npos)
            return Outcome::unavailable;
        if (!loaded_)
        {
            if (sceSysmoduleLoadModule(ORBIS_SYSMODULE_IME_DIALOG) != 0)
                return Outcome::unavailable;
            loaded_ = true;
            // Another consumer can already own CommonDialog.
            sceCommonDialogInitialize();
        }
        std::copy(initial.begin(), initial.end(), text_);
        std::copy(title.begin(), title.end(), title_);
        settings_ = {};
        settings_.userId = user;
        settings_.type = static_cast<OrbisImeType>(options.type);
        settings_.enterLabel = static_cast<OrbisButtonLabel>(options.enterLabel);
        settings_.maxTextLength = options.maxLength;
        settings_.inputTextBuffer = reinterpret_cast<wchar_t*>(text_);
        settings_.title = title.empty() ? nullptr : reinterpret_cast<const wchar_t*>(title_);
        settings_.posx = 960;
        settings_.posy = 540;
        settings_.horizontalAlignment = ORBIS_H_CENTER;
        settings_.verticalAlignment = ORBIS_V_CENTER;
        // Avoid racing dismissal of the previous system panel.
        if (nextOpen_ > Clock::now())
            std::this_thread::sleep_until(nextOpen_);
        initCode_ = sceImeDialogInit(&settings_, nullptr);
        if (initCode_ != 0)
        {
            clear();
            return Outcome::unavailable;
        }
        busy_ = true;
        OrbisDialogStatus state;
        do
        {
            state = sceImeDialogGetStatus();
        } while (state == ORBIS_DIALOG_STATUS_RUNNING && pump());
        OrbisDialogResult result{};
        const bool ok = state == ORBIS_DIALOG_STATUS_STOPPED &&
                        sceImeDialogGetResult(&result) == 0;
        poisoned_ = sceImeDialogTerm() != 0;
        nextOpen_ = Clock::now() + std::chrono::milliseconds(500);
        busy_ = false;
        if (poisoned_)
            return Outcome::failed;
        struct Cleanup
        {
            Dialog& self;
            ~Cleanup() { self.clear(); }
        } cleanup{*this};
        if (!ok)
            return Outcome::failed;
        if (result.endstatus == ORBIS_DIALOG_CANCEL || result.endstatus == ORBIS_DIALOG_ABORD)
            return Outcome::cancelled;
        const auto bound = text_ + options.maxLength + 1;
        const auto end = std::find(text_, bound, u'\0');
        if (result.endstatus != ORBIS_DIALOG_OK || end == bound)
            return Outcome::failed;
        return commit(std::u16string_view(text_, end - text_)) ? Outcome::accepted : Outcome::failed;
    }

private:
    void clear()
    {
        std::fill_n(text_, limit + 1, 0);
        std::fill_n(title_, 65, 0);
    }
    static constexpr unsigned limit = Options::Capacity;
    alignas(8) char16_t text_[limit + 1]{};
    alignas(8) char16_t title_[65]{};
    OrbisImeDialogSetting settings_{};
    using Clock = std::chrono::steady_clock;
    Clock::time_point nextOpen_{};
    int initCode_{};
    bool busy_{}, loaded_{}, poisoned_{};
};
}
