/* SPDX-License-Identifier: MIT */
/* Test XML synthétique local : aucune ressource externe ouverte. */
#define _POSIX_C_SOURCE 200809L
#include <libxml/parser.h>
#include <libxml/catalog.h>
#include <stdlib.h>
#include <libxml/tree.h>
#include <libxml/xpath.h>
#include <libxml/xmlschemas.h>
#include <libxml/xmlwriter.h>
#include <libxml/c14n.h>
#include <libxml/xmlerror.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    unsigned denied, errors;
    int last;
} Policy;

static xmlParserErrors deny_resource(void *opaque,const char *url,const char *public_id,
                                    xmlResourceType type,xmlParserInputFlags flags,xmlParserInput **out)
{
    Policy *p=(Policy *)opaque;
    (void)public_id; (void)type; (void)flags;
    *out=NULL;
    if(url && !strcmp(url,"urn:ps4kit:external-schema")) p->denied++;
    return XML_IO_EACCES;
}
static void report_error(void *opaque,const xmlError *error)
{
    Policy *p=(Policy *)opaque;
    if(error) { p->errors++; p->last=error->code; }
}

static int contents(xmlDoc *doc)
{
    if(!doc) return 1;
    xmlXPathContext *xpath=xmlXPathNewContext(doc);
    xmlXPathObject *value=NULL;
    int status=1;
    if(xpath) {
        value=xmlXPathEvalExpression(BAD_CAST "string(/root/item[@id='2'])",xpath);
        if(value && value->type==XPATH_STRING && value->stringval
            && !xmlStrcmp(value->stringval,BAD_CAST "café")) status=0;
    }
    xmlXPathFreeObject(value);
    xmlXPathFreeContext(xpath);
    return status;
}

static int catalog(const char *path)
{
    const xmlChar *uri=BAD_CAST "urn:ps4kit:catalog-test";
    const xmlChar *expected=BAD_CAST "urn:ps4kit:synthetic-result";
    if(unsetenv("XML_CATALOG_FILES")!=0) return 1;
    xmlChar *resolved=xmlCatalogResolveURI(uri);
    if(resolved) { xmlFree(resolved); return 1; }
    void *local=xmlCatalogAddLocal(NULL,BAD_CAST path);
    if(!local) return 1;
    resolved=xmlCatalogLocalResolveURI(local,uri);
    const int local_ok=resolved && !xmlStrcmp(resolved,expected);
    xmlFree(resolved); xmlCatalogFreeLocal(local);
    if(!local_ok) return 1;
    xmlCatalogCleanup();
    if(setenv("XML_CATALOG_FILES",path,1)!=0) return 1;
    resolved=xmlCatalogResolveURI(uri);
    const int env_ok=resolved && !xmlStrcmp(resolved,expected);
    xmlFree(resolved);
    xmlCatalogCleanup();
    if(unsetenv("XML_CATALOG_FILES")!=0 || !env_ok) return 1;
    puts("Catalogue XML : aucun implicite, API et env explicites OK");
    return 0;
}

int main(int argc,char **argv)
{
    const char document[]="<root><item id='1'>éclair</item><item id='2'>café</item></root>";
    const char schema_text[]=
        "<xs:schema xmlns:xs='http://www.w3.org/2001/XMLSchema'>"
        "<xs:element name='root'><xs:complexType><xs:sequence>"
        "<xs:element name='item' minOccurs='1' maxOccurs='unbounded'>"
        "<xs:complexType><xs:simpleContent><xs:extension base='xs:string'>"
        "<xs:attribute name='id' type='xs:integer' use='required'/>"
        "</xs:extension></xs:simpleContent></xs:complexType>"
        "</xs:element></xs:sequence></xs:complexType></xs:element></xs:schema>";
    const char linked[]="<!DOCTYPE root SYSTEM 'urn:ps4kit:external-schema'><root/>";
    int status=1, length=0;
    xmlParserCtxt *ctxt=NULL,*external=NULL;
    xmlDoc *doc=NULL,*copy=NULL,*gzip=NULL,*reference=NULL,*written=NULL;
    xmlSchemaParserCtxt *sp=NULL;
    xmlSchema *schema=NULL;
    xmlSchemaValidCtxt *sv=NULL;
    xmlChar *serialized=NULL,*canonical=NULL;
    xmlBuffer *buffer=NULL;
    xmlTextWriter *writer=NULL;
    Policy policy={0,0,0};
    const int options=XML_PARSE_NONET|XML_PARSE_NO_XXE;
    if(argc!=3 || LIBXML_VERSION!=21504 || catalog(argv[2])) return 1;
    xmlInitParser();
    if(!xmlHasFeature(XML_WITH_THREAD) || !xmlHasFeature(XML_WITH_ICONV)
        || !xmlHasFeature(XML_WITH_ZLIB) || !xmlHasFeature(XML_WITH_XPATH)
        || !xmlHasFeature(XML_WITH_SCHEMAS) || !xmlHasFeature(XML_WITH_SCHEMATRON)
        || !xmlHasFeature(XML_WITH_XINCLUDE) || !xmlHasFeature(XML_WITH_C14N)
        || xmlHasFeature(XML_WITH_MODULES) || xmlHasFeature(XML_WITH_HTTP)) goto end;
    ctxt=xmlNewParserCtxt();
    if(!ctxt) goto end;
    xmlCtxtSetResourceLoader(ctxt,deny_resource,&policy);
    xmlCtxtSetErrorHandler(ctxt,report_error,&policy);
    doc=xmlCtxtReadMemory(ctxt,document,(int)strlen(document),NULL,"UTF-8",options);
    if(contents(doc) || policy.denied || policy.errors) goto end;
    sp=xmlSchemaNewMemParserCtxt(schema_text,(int)strlen(schema_text));
    if(!sp) goto end;
    xmlSchemaSetResourceLoader(sp,deny_resource,&policy);
    schema=xmlSchemaParse(sp);
    if(!schema || !(sv=xmlSchemaNewValidCtxt(schema)) || xmlSchemaValidateDoc(sv,doc)!=0)
        goto end;
    xmlDocDumpMemoryEnc(doc,&serialized,&length,"UTF-8");
    if(!serialized || length<=0 || !(copy=xmlReadMemory((const char *)serialized,length,NULL,"UTF-8",options))
        || contents(copy)) goto end;
    {
        const char expected[]="<root><item id=\"1\">éclair</item><item id=\"2\">café</item></root>";
        if(xmlC14NDocDumpMemory(doc,NULL,XML_C14N_1_0,NULL,0,&canonical)!=(int)strlen(expected)
            || !canonical || strcmp((const char *)canonical,expected)) goto end;
    }
    buffer=xmlBufferCreate();
    if(!buffer || !(writer=xmlNewTextWriterMemory(buffer,0))
        || xmlTextWriterStartDocument(writer,NULL,"UTF-8",NULL)<0
        || xmlTextWriterStartElement(writer,BAD_CAST "message")<0
        || xmlTextWriterWriteString(writer,BAD_CAST "café")<0
        || xmlTextWriterEndElement(writer)<0 || xmlTextWriterEndDocument(writer)<0)
        goto end;
    xmlFreeTextWriter(writer); writer=NULL;
    written=xmlReadMemory((const char *)xmlBufferContent(buffer),xmlBufferLength(buffer),NULL,"UTF-8",options);
    if(!written || !xmlDocGetRootElement(written)
        || xmlStrcmp(xmlDocGetRootElement(written)->name,BAD_CAST "message")) goto end;
    gzip=xmlReadFile(argv[1],"UTF-8",options|XML_PARSE_UNZIP);
    if(contents(gzip)) goto end;
    external=xmlNewParserCtxt();
    if(!external) goto end;
    xmlCtxtSetResourceLoader(external,deny_resource,&policy);
    xmlCtxtSetErrorHandler(external,report_error,&policy);
    /* NO_XXE : aucune tentative de charger le DTD externe. */
    reference=xmlCtxtReadMemory(external,linked,(int)strlen(linked),NULL,"UTF-8",options|XML_PARSE_DTDLOAD);
    if(!reference || policy.denied || policy.errors) goto end;
    xmlFreeDoc(reference); reference=NULL;
    /* Même avec demande de chargement, l'interface d'I/O autorisée est ce
     * callback local refusant le DTD. Aucun URI n'est ouvert. */
    reference=xmlCtxtReadMemory(external,linked,(int)strlen(linked),NULL,"UTF-8",XML_PARSE_NONET|XML_PARSE_DTDLOAD);
    if(policy.denied!=1 || !policy.errors || policy.last!=XML_IO_EACCES) goto end;
    status=0;
end:
    xmlFreeDoc(reference); xmlFreeParserCtxt(external);
    xmlFreeDoc(gzip); xmlFreeDoc(written);
    xmlFreeTextWriter(writer); xmlBufferFree(buffer);
    xmlFree(canonical); xmlFree(serialized); xmlFreeDoc(copy);
    xmlSchemaFreeValidCtxt(sv); xmlSchemaFree(schema); xmlSchemaFreeParserCtxt(sp);
    xmlFreeDoc(doc); xmlFreeParserCtxt(ctxt);
    printf("libxml2 %s XML/XPath/schema/C14N/writer/gzip, refus externe=%u erreurs=%u code=%d (%s)\n",
           LIBXML_DOTTED_VERSION,policy.denied,policy.errors,policy.last,status?"ECHEC":"OK");
    return status;
}
