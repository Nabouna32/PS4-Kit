/* SPDX-License-Identifier: MIT */
#include <plist/plist.h>
#include <errno.h>
#include <stddef.h>
#include <stdio.h>

static unsigned calls;
int __wrap_getentropy(void *buffer, size_t length)
{
    (void)buffer; (void)length;
    ++calls;
    errno=EIO;
    return -1;
}
int main(void)
{
    plist_t p=plist_new_dict();
    if (!p || plist_dict_set_item(p,"sample",plist_new_string("ordinary"))!=PLIST_ERR_SUCCESS) return 1;
    char *bytes=NULL;
    uint32_t length=0;
    plist_err_t rc=plist_to_bin(p,&bytes,&length);
    if (rc!=PLIST_ERR_NO_MEM || calls==0 || bytes!=NULL) return 2;
    plist_free(p);
    puts("PASS échec getentropy : sérialisation refusée, aucun sel faible");
    return 0;
}
