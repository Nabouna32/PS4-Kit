// SPDX-License-Identifier: MIT
#include <zlib.h>
#include <stdio.h>
#include <string.h>
#include <stddef.h>
int main(int argc,char **argv) {
  if(argc!=2) return 1;
  static const unsigned char message[]="PS4 Kit original synthetic compression exercise -- 0123456789";
  unsigned char compressed[256], decoded[sizeof message];
  uLongf n=sizeof compressed, d=sizeof decoded;
  if(strcmp(zlibVersion(),ZLIB_VERSION)||compress2(compressed,&n,message,sizeof message,6)!=Z_OK||
    uncompress(decoded,&d,compressed,n)!=Z_OK||d!=sizeof message||memcmp(message,decoded,d)) return 2;
  z_size_t new_n=sizeof compressed, new_d=sizeof decoded;
  if(compress_z(compressed,&new_n,message,sizeof message)!=Z_OK||
    uncompress_z(decoded,&new_d,compressed,new_n)!=Z_OK||new_d!=sizeof message||
    memcmp(message,decoded,new_d)) return 7;
  gzFile f=gzopen(argv[1],"wb"); if(!f) return 3;
  if(gzwrite(f,message,sizeof message)!=(int)sizeof message||gzclose(f)!=Z_OK) return 4;
  f=gzopen(argv[1],"rb"); if(!f) return 5;
  if(gzseek(f,16,SEEK_SET)!=16||gzread(f,decoded,sizeof message-16)!=(int)sizeof message-16||
    memcmp(message+16,decoded,sizeof message-16)||gzclose(f)!=Z_OK) return 6;
  printf("zlib %s stream %zu gz_header %zu off %zu CRC %08lx bytes %lu\n",zlibVersion(),sizeof(z_stream),sizeof(gz_header),sizeof(z_off_t),(unsigned long)crc32(0,message,sizeof message),(unsigned long)n);
  return 0;
}
