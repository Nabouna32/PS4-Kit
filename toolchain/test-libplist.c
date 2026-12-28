/* SPDX-License-Identifier: MIT */
#include <plist/plist.h>
#include <stdio.h>
#include <string.h>

#define REQUIRE(x) do { if (!(x)) { fprintf(stderr,"Échec ligne %d\n",__LINE__); return 1; } } while (0)
static const char title[]="café 日本語 🎵";
static int verify(plist_t p, int typed)
{
    REQUIRE(p && plist_dict_get_size(p)==(typed?3u:2u));
    char *value=NULL;
    plist_get_string_val(plist_dict_get_item(p,"title"),&value);
    REQUIRE(value && !strcmp(value,title));
    plist_mem_free(value);
    plist_t array=plist_dict_get_item(p,"items");
    REQUIRE(array && plist_array_get_size(array)==2);
    plist_get_string_val(plist_array_get_item(array,1),&value);
    REQUIRE(value && !strcmp(value,"second"));
    plist_mem_free(value);
    if(typed) {
        uint64_t n=0;
        plist_get_uint_val(plist_dict_get_item(p,"number"),&n);
        REQUIRE(n==123456789u);
    }
    return 0;
}
int main(void)
{
    plist_t p=plist_new_dict(), a=plist_new_array();
    REQUIRE(p && a);
    REQUIRE(plist_dict_set_item(p,"title",plist_new_string(title))==PLIST_ERR_SUCCESS);
    REQUIRE(plist_array_append_item(a,plist_new_string("first"))==PLIST_ERR_SUCCESS);
    REQUIRE(plist_array_append_item(a,plist_new_string("second"))==PLIST_ERR_SUCCESS);
    REQUIRE(plist_dict_set_item(p,"items",a)==PLIST_ERR_SUCCESS);
    char *bytes=NULL;
    uint32_t length=0;
    plist_t parsed=NULL;
    REQUIRE(plist_to_openstep(p,&bytes,&length,1)==PLIST_ERR_SUCCESS && bytes && length>0);
    REQUIRE(plist_from_openstep(bytes,length,&parsed)==PLIST_ERR_SUCCESS && verify(parsed,0)==0);
    plist_free(parsed); parsed=NULL; plist_mem_free(bytes); bytes=NULL;
    REQUIRE(plist_dict_set_item(p,"number",plist_new_uint(123456789))==PLIST_ERR_SUCCESS);
    REQUIRE(plist_to_xml(p,&bytes,&length)==PLIST_ERR_SUCCESS && bytes && length>0);
    REQUIRE(plist_from_xml(bytes,length,&parsed)==PLIST_ERR_SUCCESS && verify(parsed,1)==0);
    plist_free(parsed); parsed=NULL; plist_mem_free(bytes); bytes=NULL;
    REQUIRE(plist_to_bin(p,&bytes,&length)==PLIST_ERR_SUCCESS && bytes && length>0);
    REQUIRE(plist_from_bin(bytes,length,&parsed)==PLIST_ERR_SUCCESS && verify(parsed,1)==0);
    plist_free(parsed); parsed=NULL; plist_mem_free(bytes); bytes=NULL;
    REQUIRE(plist_to_json(p,&bytes,&length,1)==PLIST_ERR_SUCCESS && bytes && length>0);
    REQUIRE(plist_from_json(bytes,length,&parsed)==PLIST_ERR_SUCCESS && verify(parsed,1)==0);
    plist_free(parsed); plist_mem_free(bytes);
    /* Un cache dictionnaire réellement rempli, sans collision synthétique ni entrée adverse. */
    for (unsigned i=0;i<520;i++) {
        char key[24];
        snprintf(key,sizeof(key),"entry-%u",i);
        REQUIRE(plist_dict_set_item(p,key,plist_new_uint(i))==PLIST_ERR_SUCCESS);
    }
    REQUIRE(plist_dict_get_size(p)==523);
    uint64_t n=0;
    plist_get_uint_val(plist_dict_get_item(p,"entry-519"),&n);
    REQUIRE(n==519);
    plist_free(p);
    puts("PASS plist XML/binaire/JSON/OpenStep, Unicode et dictionnaire");
    return 0;
}
