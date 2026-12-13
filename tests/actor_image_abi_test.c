#include "atto_actor_image_abi_v1.h"
#include <stddef.h>
#include <stdint.h>
_Static_assert(sizeof(atto_actor_image_abi_v1)==56,"descriptor size");
_Static_assert(offsetof(atto_actor_image_abi_v1,magic)==0,"magic");
_Static_assert(offsetof(atto_actor_image_abi_v1,abi_version)==8,"version");
_Static_assert(offsetof(atto_actor_image_abi_v1,field_count)==16,"fields");
_Static_assert(offsetof(atto_actor_image_abi_v1,state_schema_id)==24,"schema");
_Static_assert(offsetof(atto_actor_image_abi_v1,protocol_id)==32,"protocol");
_Static_assert(offsetof(atto_actor_image_abi_v1,flags)==40,"flags");
_Static_assert(offsetof(atto_actor_image_abi_v1,supervisor_protocol_id)==48,"supervisor");
#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)
#define BAD(field,value,status) do { b=a; b.field=(value); \
 CHECK(atto_image_abi_check_v1(&a,&b)==(status)); \
 CHECK(atto_image_abi_check_v1(&b,&a)==(status)); } while (0)
int main(void) {
 atto_actor_image_abi_v1 a={ATTO_IMAGE_MAGIC_V1,ATTO_IMAGE_VERSION_V1,2,3,4,0,5}, b=a;
 CHECK(atto_image_abi_check_v1(&a,&b)==ATTO_IMAGE_ABI_OK);
 CHECK(atto_image_abi_check_v1(NULL,&b)==ATTO_IMAGE_ABI_INVALID);
 CHECK(atto_image_abi_check_v1(&a,NULL)==ATTO_IMAGE_ABI_INVALID);
 CHECK(atto_image_abi_check_v1(NULL,NULL)==ATTO_IMAGE_ABI_INVALID);
 BAD(magic,0,ATTO_IMAGE_ABI_INVALID);
 BAD(abi_version,2,ATTO_IMAGE_ABI_INVALID);
 BAD(field_count,UINT64_MAX,ATTO_IMAGE_ABI_INVALID);
 BAD(field_count,0,ATTO_IMAGE_ABI_INVALID);
 BAD(field_count,3,ATTO_IMAGE_ABI_INCOMPATIBLE);
 BAD(state_schema_id,0,ATTO_IMAGE_ABI_INCOMPATIBLE);
 BAD(protocol_id,0,ATTO_IMAGE_ABI_INCOMPATIBLE);
 BAD(supervisor_protocol_id,0,ATTO_IMAGE_ABI_INVALID);
 BAD(supervisor_protocol_id,6,ATTO_IMAGE_ABI_INCOMPATIBLE);
 for(unsigned i=0;i<64;i++) {
   atto_image_abi_status expected = i == 0 ? ATTO_IMAGE_ABI_INCOMPATIBLE : ATTO_IMAGE_ABI_INVALID;
   BAD(flags,UINT64_C(1)<<i,expected);
   CHECK(atto_image_abi_check_v1(&b,&b)==expected);
   CHECK(atto_image_abi_check_v1(&a,&b)==atto_image_compatible_v1(&a,&b));
 }
 return 0;
}
