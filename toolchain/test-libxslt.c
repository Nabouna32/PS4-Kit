/* SPDX-License-Identifier: MIT */
#include <libxml/parser.h>
#include <libxml/tree.h>
#include <libxslt/xslt.h>
#include <libxslt/transform.h>
#include <libxslt/xsltutils.h>
#include <libxslt/security.h>
#include <libexslt/exslt.h>
#include <stdio.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "XSLT ligne %d : %s\n", __LINE__, #x); return 1; } } while (0)
static const char *allowed_path;
static int allow_file(xsltSecurityPrefsPtr sec,xsltTransformContextPtr ctx,const char *url)
{
    (void)sec; (void)ctx;
    return url && allowed_path && strcmp(url,allowed_path)==0;
}
int main(int argc,char **argv)
{
    const char xml[]="<root><item id='2'>café</item><item id='1'>éclair</item></root>";
    const char xsl[]="<xsl:stylesheet version='1.0' xmlns:xsl='http://www.w3.org/1999/XSL/Transform'"
       " xmlns:math='http://exslt.org/math' exclude-result-prefixes='math'>"
       "<xsl:output method='text'/><xsl:template match='/'>"
       "<xsl:for-each select='root/item'><xsl:sort select='@id' data-type='number'/>"
       "<xsl:value-of select='.'/><xsl:text>|</xsl:text></xsl:for-each>"
       "<xsl:value-of select='math:max(root/item/@id)'/></xsl:template></xsl:stylesheet>";
    const char expected[]="éclair|café|2";
    CHECK(argc==2 && LIBXSLT_VERSION==10145 && LIBEXSLT_VERSION==825);
    exsltRegisterAll();
    xmlDocPtr style_doc=xmlReadMemory(xsl,(int)strlen(xsl),NULL,"UTF-8",XML_PARSE_NONET|XML_PARSE_NO_XXE);
    CHECK(style_doc!=NULL);
    xsltStylesheetPtr style=xsltParseStylesheetDoc(style_doc);
    CHECK(style!=NULL);
    xmlDocPtr doc=xmlReadMemory(xml,(int)strlen(xml),NULL,"UTF-8",XML_PARSE_NONET|XML_PARSE_NO_XXE);
    CHECK(doc!=NULL);
    for(int i=0;i<2;++i) {
        xmlDocPtr result=xsltApplyStylesheet(style,doc,NULL);
        CHECK(result!=NULL);
        xmlChar *text=NULL; int len=0;
        CHECK(xsltSaveResultToString(&text,&len,result,style)>=0 && text!=NULL);
        CHECK(len==(int)strlen(expected) && memcmp(text,expected,(size_t)len)==0);
        xmlFree(text); xmlFreeDoc(result);
    }
    xsltFreeStylesheet(style);
    xmlFreeDoc(doc);
    /* Un fichier de style local créé pour ce test est opt-in par politique. */
    allowed_path=argv[1];
    CHECK(xsltGetDefaultSecurityPrefs()==NULL);
    CHECK(xsltCheckRead(NULL,NULL,BAD_CAST allowed_path)==0);
    xsltSecurityPrefsPtr policy=xsltNewSecurityPrefs();
    CHECK(policy!=NULL && xsltSetSecurityPrefs(policy,XSLT_SECPREF_READ_FILE,allow_file)==0);
    xsltSetDefaultSecurityPrefs(policy);
    style=xsltParseStylesheetFile(BAD_CAST allowed_path);
    CHECK(style!=NULL);
    xsltFreeStylesheet(style);
    xsltSetDefaultSecurityPrefs(NULL);
    xsltFreeSecurityPrefs(policy);
    puts("XSLT 1.1.45 / EXSLT 0.8.25 : Unicode, tri, math:max, résultat stable et lecture explicite OK");
    return 0;
}
