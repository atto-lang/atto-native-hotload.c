#include "atto_image_admission.h"
#include <stdint.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)
struct context { uint8_t *source; int calls; int verdict; };
static int verify(const uint8_t *p,size_t n,void *opaque) {
    struct context *c=opaque;
    c->calls++;
    if(n!=3 || memcmp(p,"abc",3)!=0 || p==c->source) return 0;
    c->source[0]='z';
    return c->verdict;
}
int main(void) {
    uint8_t source[]="abc";
    struct context c={source,0,1};
    atto_admitted_bytes *out=NULL;
    CHECK(atto_image_admit(source,3,2,verify,&c,&out)==ATTO_ADMIT_LIMIT);
    CHECK(atto_image_admit(source,SIZE_MAX,SIZE_MAX,verify,&c,&out)==ATTO_ADMIT_LIMIT);
    CHECK(atto_image_admit(source,0,3,verify,&c,&out)==ATTO_ADMIT_INVALID);
    CHECK(atto_image_admit(NULL,3,3,verify,&c,&out)==ATTO_ADMIT_INVALID);
    CHECK(atto_image_admit(source,3,3,NULL,&c,&out)==ATTO_ADMIT_INVALID);
    CHECK(atto_image_admit(source,3,3,verify,&c,NULL)==ATTO_ADMIT_INVALID);
    CHECK(c.calls==0 && out==NULL);
    for(int v=-1;v<=2;v++) {
        memcpy(source,"abc",3); c.verdict=v;
        atto_admit_status s=atto_image_admit(source,3,3,verify,&c,&out);
        if(v==1) {
            CHECK(s==ATTO_ADMIT_OK && out);
            CHECK(atto_admitted_size(out)==3);
            CHECK(memcmp(atto_admitted_data(out),"abc",3)==0 && source[0]=='z');
            atto_admitted_free(out); out=NULL;
        } else CHECK(s==ATTO_ADMIT_DENIED && out==NULL);
    }
    CHECK(c.calls==4);
    CHECK(atto_admitted_data(NULL)==NULL && atto_admitted_size(NULL)==0);
    atto_admitted_free(NULL);
    return 0;
}
