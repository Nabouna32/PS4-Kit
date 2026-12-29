/* SPDX-License-Identifier: MIT */
/* Contrat ordinaire du fournisseur et de ses dépendances, aucun réseau. */
#include <stdio.h>
#include <string.h>
#include <locale.h>
#include <curl/curl.h>
#include <curl/urlapi.h>

static int protocol(const curl_version_info_data *v,const char *name)
{
    for (const char *const *p=v->protocols;*p;++p)
        if (!strcmp(*p,name)) return 1;
    return 0;
}
#define CHECK(e) do { if (!(e)) { fprintf(stderr,"curl : %s\n",#e); rc=1; goto done; } } while (0)
int main(void)
{
    int rc=0;
    CURL *easy=NULL;
    CURLM *multi=NULL;
    CURLU *url=NULL;
    char *host=NULL;
    const int features=CURL_VERSION_SSL|CURL_VERSION_HTTP2|CURL_VERSION_BROTLI|
        CURL_VERSION_ZSTD|CURL_VERSION_IDN|CURL_VERSION_IPV6|CURL_VERSION_LIBZ;
    if (curl_global_init(CURL_GLOBAL_DEFAULT)!=CURLE_OK) return 1;
    const curl_version_info_data *v=curl_version_info(CURLVERSION_NOW);
    CHECK(v && !strcmp(v->version,LIBCURL_VERSION) && v->version_num==LIBCURL_VERSION_NUM);
    CHECK(v->ssl_version && strstr(v->ssl_version,"OpenSSL/3.5.10"));
    CHECK(v->brotli_version && !strcmp(v->brotli_version,"brotli/1.2.1"));
    CHECK(v->nghttp2_version && !strcmp(v->nghttp2_version,"1.72.0"));
    CHECK(v->zstd_version && !strcmp(v->zstd_version,"zstd/1.6.0"));
    CHECK(v->libidn && !strcmp(v->libidn,"2.3.8"));
    CHECK(protocol(v,"http") && protocol(v,"https") && protocol(v,"ftp") && protocol(v,"ftps"));
#if LIBCURL_VERSION_NUM == 0x081600
    CHECK(protocol(v,"smb") && protocol(v,"smbs") && (v->features & CURL_VERSION_NTLM));
#elif LIBCURL_VERSION_NUM == 0x081800
    CHECK(!protocol(v,"smb") && !protocol(v,"smbs"));
#else
#error Unqualified curl version
#endif
    CHECK((v->features & features)==features);
    CHECK(setlocale(LC_CTYPE,"C.UTF-8")!=NULL);
    url=curl_url();
    CHECK(url && curl_url_set(url,CURLUPART_URL,"https://b\xc3\xbc" "cher.invalid/fixture",0)==CURLUE_OK);
    CHECK(curl_url_get(url,CURLUPART_HOST,&host,CURLU_PUNYCODE)==CURLUE_OK &&
          !strcmp(host,"xn--bcher-kva.invalid"));
    easy=curl_easy_init();
    multi=curl_multi_init();
    CHECK(easy && multi);
    CHECK(curl_easy_setopt(easy,CURLOPT_URL,"https://127.0.0.1/fixture")==CURLE_OK);
    CHECK(curl_multi_add_handle(multi,easy)==CURLM_OK);
    CHECK(curl_multi_wakeup(multi)==CURLM_OK);
    CHECK(curl_multi_remove_handle(multi,easy)==CURLM_OK);
done:
    if (multi) curl_multi_cleanup(multi);
    if (easy) curl_easy_cleanup(easy);
    if (host) curl_free(host);
    if (url) curl_url_cleanup(url);
    curl_global_cleanup();
    if (!rc) puts("curl " LIBCURL_VERSION " : fournisseurs, protocoles, IDNA et multi/wakeup sans connexion");
    return rc;
}
