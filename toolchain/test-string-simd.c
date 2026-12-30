// SPDX-License-Identifier: MIT
#define _GNU_SOURCE
#include <assert.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

// La traduction hôte renomme uniquement les cinq symboles du runtime ;
// la libc et les sanitizers gardent leurs propres fonctions mémoire.
void *ps4_test_memcpy(void *,const void *,size_t);
void *ps4_test_memmove(void *,const void *,size_t);
void *ps4_test_memset(void *,int,size_t);
int ps4_test_memcmp(const void *,const void *,size_t);
int ps4_test_bcmp(const void *,const void *,size_t);

static unsigned sign(int value) { return value<0?1u:value>0?2u:0u; }
static void fill(unsigned char *p,size_t n,unsigned seed)
{
    for (size_t i=0;i<n;++i) p[i]=(unsigned char)((i*131u+seed*17u)^(i>>3));
}
static void compare(const unsigned char *a,const unsigned char *b,size_t n)
{
    int ref=memcmp(a,b,n);
    assert(sign(ps4_test_memcmp(a,b,n))==sign(ref));
    assert((ps4_test_bcmp(a,b,n)==0)==(ref==0));
}

static void independent(void)
{
    // Distinct live allocated objects: pointer-compare ASan must accept this
    // call; the old relational pointer implementation fails immediately.
    unsigned char *a=malloc(128),*b=malloc(128);
    assert(a && b);fill(a,128,1);fill(b,128,2);
    assert(ps4_test_memmove(b,a,128)==b);
    assert(!memcmp(a,b,128)); free(a);free(b);
}

static void disjoint(void)
{
    unsigned char src[1152], dst[1152], ref[1152];
    const size_t sizes[]={0,1,2,3,4,5,7,8,9,15,16,17,23,24,31,32,33,47,48,49,
                          63,64,65,95,96,97,127,128,129,255,256,257,511,512,513,1023,1024};
    fill(src,sizeof(src),3);
    for (size_t j=0;j<sizeof(sizes)/sizeof(sizes[0]);++j) {
        const size_t n=sizes[j];
        for (size_t sa=0;sa<16;++sa) for(size_t da=0;da<16;++da) {
            memset(dst,0x55,sizeof(dst)); memset(ref,0x55,sizeof(ref));
            memcpy(ref+da,src+sa,n);
            assert(ps4_test_memcpy(dst+da,src+sa,n)==dst+da);
            assert(!memcmp(dst,ref,sizeof(dst))); compare(dst+da,src+sa,n);
            if (n) {
                dst[da+n-1]^=0x80;
                compare(dst+da,src+sa,n); compare(src+sa,dst+da,n);
            }
            memset(dst,0x33,sizeof(dst));memset(ref,0x33,sizeof(ref));
            memmove(ref+da,src+sa,n);
            assert(ps4_test_memmove(dst+da,src+sa,n)==dst+da);
            assert(!memcmp(dst,ref,sizeof(dst)));
            // int c truncates to unsigned char, including negative values.
            memset(ref+da,-7,n);
            assert(ps4_test_memset(dst+da,-7,n)==dst+da);
            assert(!memcmp(dst,ref,sizeof(dst)));
        }
    }
}

static void first_difference(void)
{
    unsigned char a[128],b[128];
    for (size_t pos=0;pos<sizeof(a);++pos) {
        memset(a,0x80,sizeof(a)); memcpy(b,a,sizeof(a));
        a[pos]=0x7f; b[pos]=0x81;
        if (pos+1<sizeof(a)) { a[pos+1]=0xff; b[pos+1]=0; }
        compare(a,b,sizeof(a)); compare(b,a,sizeof(a));
        // Un octet après le périmètre ne doit rien changer.
        compare(a,b,pos);
    }
}

static void overlap(void)
{
    unsigned char actual[384],ref[384];
    for (size_t n=0;n<=257;++n) for(int delta=-32;delta<=32;++delta) {
        const size_t from=48,to=(size_t)(48+delta);
        fill(actual,sizeof(actual),(unsigned)n);memcpy(ref,actual,sizeof(actual));
        memmove(ref+to,ref+from,n);
        assert(ps4_test_memmove(actual+to,actual+from,n)==actual+to);
        assert(!memcmp(actual,ref,sizeof(actual)));
    }
}

static void guarded(void)
{
    long page=sysconf(_SC_PAGESIZE);assert(page>=4096);
    size_t p=(size_t)page;
    unsigned char *a=mmap(NULL,3*p,PROT_NONE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    unsigned char *b=mmap(NULL,3*p,PROT_NONE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    assert(a!=MAP_FAILED && b!=MAP_FAILED);
    assert(!mprotect(a+p,p,PROT_READ|PROT_WRITE));
    assert(!mprotect(b+p,p,PROT_READ|PROT_WRITE));
    for(size_t n=0;n<=257;++n) for(unsigned left=0;left<2;++left) {
        unsigned char *src=a+p+(left?0:p-n),*dst=b+p+(left?0:p-n);
        fill(src,n,7);assert(ps4_test_memcpy(dst,src,n)==dst);
        compare(dst,src,n);assert(ps4_test_memmove(dst,src,n)==dst);
        assert(!memcmp(dst,src,n));assert(ps4_test_memset(dst,0x186,n)==dst);
        for(size_t i=0;i<n;++i) assert(dst[i]==0x86);
    }
    // Full page, every byte accessible and neither neighbor accessible.
    fill(a+p,p,8);ps4_test_memcpy(b+p,a+p,p);compare(a+p,b+p,p);
    assert(ps4_test_memmove(a+p,a+p,p)==a+p);compare(a+p,b+p,p);
    assert(!munmap(a,3*p) && !munmap(b,3*p));
}
int main(void)
{
    independent();disjoint();first_difference();overlap();guarded();
    puts("PASS SSE2 memory: disjoint allocations, alignments, overlap, guard pages, zero and sign");
    return 0;
}
