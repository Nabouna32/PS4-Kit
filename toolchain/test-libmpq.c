// SPDX-License-Identifier: MIT
#include <libmpq/mpq.h>
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
int main(int argc, char **argv)
{
    assert(argc==2);
    mpq_archive_s *archive = 0;
    mpq_writer_s *writer = 0;
    const mpq_archive_create_options_s create = {LIBMPQ_ARCHIVE_VERSION_1, 16, 4096, 0, 0};
    const mpq_file_options_s ordinary = {LIBMPQ_FILE_FLAG_COMPRESS,LIBMPQ_COMPRESSION_ZLIB,
                                       LIBMPQ_COMPRESSION_ZLIB,0,0};
    uint8_t input[6000],output[6000];
    for (size_t i=0;i<sizeof(input);++i) input[i]=(uint8_t)(i%31);
    assert(libmpq__archive_create(&archive,argv[1],&create)==0);
    assert(libmpq__writer_begin(archive,"witness.dat",sizeof(input),&ordinary,&writer)==0);
    assert(libmpq__writer_write(writer,input,sizeof(input))==0);
    assert(libmpq__writer_finish(writer)==0);
    assert(libmpq__archive_close(archive)==0);
    archive=0;
    assert(libmpq__archive_open(&archive,argv[1],0)==0);
    uint32_t file=0;
    libmpq__off_t size=0,transferred=0;
    assert(libmpq__file_number(archive,"witness.dat",&file)==0);
    assert(libmpq__file_size_unpacked(archive,file,&size)==0 && size==sizeof(input));
    assert(libmpq__file_read(archive,file,output,sizeof(output),&transferred)==0);
    assert(transferred==sizeof(input) && memcmp(input,output,sizeof(input))==0);
    assert(libmpq__file_number(archive,"absent.dat",&file)!=0);
    assert(libmpq__archive_close(archive)==0);

    /* This path was created by this witness above, not supplied media. */
    FILE *invalid=fopen(argv[1],"wb");
    assert(invalid);
    assert(fwrite("bad",1,3,invalid)==3);
    assert(fclose(invalid)==0);
    archive=0;
    assert(libmpq__archive_open(&archive,argv[1],0)!=0);
    return 0;
}
