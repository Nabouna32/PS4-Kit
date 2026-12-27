/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include <fontconfig/fontconfig.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "Fontconfig ligne %d : %s\n", __LINE__, #x); return 1; } } while (0)
static int verify(FcConfig *config, const char *fonts, const char *cache)
{
    FcFontSet *set = FcConfigGetFonts(config, FcSetSystem);
    CHECK(set != NULL && set->nfont == 2);
    char path[4096];
    int n = snprintf(path, sizeof(path), "%s/DejaVuSans.ttf", fonts);
    CHECK(n > 0 && (size_t)n < sizeof(path));
    FcStrList *dirs = FcConfigGetCacheDirs(config);
    CHECK(dirs != NULL);
    FcChar8 *dir = FcStrListNext(dirs);
    CHECK(dir != NULL && strcmp((const char *)dir, cache) == 0 && FcStrListNext(dirs) == NULL);
    FcStrListDone(dirs);
    FcPattern *pattern = FcPatternCreate();
    CHECK(pattern != NULL && FcPatternAddString(pattern, FC_FAMILY, (const FcChar8 *)"DejaVu Sans"));
    FcCharSet *charset = FcCharSetCreate();
    CHECK(charset != NULL && FcCharSetAddChar(charset, 0xe9) && FcPatternAddCharSet(pattern, FC_CHARSET, charset));
    FcCharSetDestroy(charset);
    CHECK(FcConfigSubstitute(config, pattern, FcMatchPattern));
    FcDefaultSubstitute(pattern);
    FcResult result;
    FcPattern *match = FcFontMatch(config, pattern, &result);
    CHECK(match != NULL && result == FcResultMatch);
    FcChar8 *name = NULL;
    CHECK(FcPatternGetString(match, FC_FILE, 0, &name) == FcResultMatch && strcmp((const char *)name, path) == 0);
    CHECK(FcPatternGetString(match, FC_FAMILY, 0, &name) == FcResultMatch && strcmp((const char *)name, "DejaVu Sans") == 0);
    FcCharSet *actual = NULL;
    CHECK(FcPatternGetCharSet(match, FC_CHARSET, 0, &actual) == FcResultMatch && FcCharSetHasChar(actual, 0xe9));
    FcPatternDestroy(match);
    FcPatternDestroy(pattern);
    FcCache *cached = FcDirCacheRead((const FcChar8 *)fonts, FcFalse, config);
    CHECK(cached != NULL && FcCacheNumFont(cached) == 2);
    FcDirCacheUnload(cached);
    return 0;
}
int main(int argc, char **argv)
{
    CHECK(FcGetVersion() == 21802);
    CHECK(argc == 4);
    CHECK(unsetenv("FONTCONFIG_FILE") == 0);
    CHECK(FcInitLoadConfig() == NULL);
    CHECK(FcConfigHome() == NULL);
    CHECK(setenv("FONTCONFIG_FILE", argv[1], 1) == 0);
    FcConfig *config = FcInitLoadConfigAndFonts();
    CHECK(config != NULL && FcConfigSetCurrent(config));
    CHECK(verify(config, argv[2], argv[3]) == 0);
    FcConfigDestroy(config);
    CHECK(unsetenv("FONTCONFIG_FILE") == 0);
    char xml[8192];
    int n = snprintf(xml, sizeof(xml), "<fontconfig><dir>%s</dir><cachedir>%s</cachedir><config><rescan><int>0</int></rescan></config></fontconfig>", argv[2], argv[3]);
    CHECK(n > 0 && (size_t)n < sizeof(xml));
    config = FcConfigCreate();
    CHECK(config != NULL && FcConfigParseAndLoadFromMemory(config, (const FcChar8 *)xml, FcTrue));
    CHECK(FcConfigBuildFonts(config) && FcConfigSetCurrent(config));
    CHECK(verify(config, argv[2], argv[3]) == 0);
    FcConfigDestroy(config);
    FcFini();
    puts("Fontconfig 2.18.2 : deux fontes, sélection U+00E9, cache explicite, fichier et mémoire OK");
    return 0;
}
