// SPDX-License-Identifier: MIT
#include <crossguid/guid.hpp>
#include <cassert>
#include <cerrno>
#include <cstring>
#include <cstdio>
#include <system_error>
#include <sys/random.h>
namespace {
ssize_t response;
int error;
unsigned calls=0;
}
extern "C" ssize_t __wrap_getrandom(void* output,size_t length,unsigned flags)
{
 ++calls;
 assert(output && length==16 && flags==0);
 std::memset(output,0xab,length);
 errno=error;
 return response;
}
int main()
{
 struct Test { ssize_t count; int supplied; int expected; };
 for (const Test& t : {Test{-1,EIO,EIO},Test{-1,ENOSYS,ENOSYS},Test{-1,EINTR,EINTR},Test{-1,0,EIO},Test{8,EINVAL,EIO},Test{0,0,EIO}})
 {
   response=t.count;error=t.supplied;
   unsigned initial=calls;
   bool caught=false;
   try {(void)xg::newGuid();}
   catch (const std::system_error& e) {caught=true;assert(e.code().value()==t.expected && e.code().category()==std::generic_category());}
   assert(caught && calls==initial+1);
 }
 response=16;error=EIO;
 const auto uuid=xg::newGuid();
 assert(uuid.bytes()[0]==0xab && uuid.bytes()[6]==0x4b && uuid.bytes()[8]==0xab);
 assert(uuid.isValid() && calls==7);
 std::puts("CrossGUID getrandom: exact count, version/variant and six visible errors PASS");
}
