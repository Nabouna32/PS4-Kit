// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>
// Test double only: not an Orbis ABI declaration. The non-default
// values are intentionally unrelated to native ordinal values.
enum OrbisImeType { ORBIS_TYPE_DEFAULT=0, ORBIS_TYPE_BASIC_LATIN=17,
    ORBIS_TYPE_TYPE_URL=27, ORBIS_TYPE_MAIL=37, ORBIS_TYPE_NUMBER=47 };
enum OrbisButtonLabel { ORBIS_BUTTON_LABEL_DEFAULT=0,
    ORBIS_BUTTON_LABEL_SEND=13, ORBIS_BUTTON_LABEL_SEARCH=23, ORBIS_BUTTON_LABEL_GO=33 };
enum OrbisHAlignment { ORBIS_H_CENTER=1 };
enum OrbisVAlignment { ORBIS_V_CENTER=1 };
enum OrbisDialogStatus { ORBIS_DIALOG_STATUS_NONE, ORBIS_DIALOG_STATUS_RUNNING, ORBIS_DIALOG_STATUS_STOPPED };
enum OrbisDialogResultStatus { ORBIS_DIALOG_OK, ORBIS_DIALOG_CANCEL, ORBIS_DIALOG_ABORD };
struct OrbisDialogResult { OrbisDialogResultStatus endstatus; };
struct OrbisImeDialogSetting {
    uint32_t userId;
    OrbisImeType type;
    OrbisButtonLabel enterLabel;
    uint32_t maxTextLength;
    wchar_t *inputTextBuffer;
    const wchar_t *title;
    float posx,posy;
    OrbisHAlignment horizontalAlignment;
    OrbisVAlignment verticalAlignment;
};
struct OrbisImeSettingsExtended {};
extern "C" int32_t sceImeDialogInit(const OrbisImeDialogSetting*, OrbisImeSettingsExtended*);
extern "C" OrbisDialogStatus sceImeDialogGetStatus();
extern "C" int32_t sceImeDialogGetResult(OrbisDialogResult*);
extern "C" int32_t sceImeDialogTerm();
