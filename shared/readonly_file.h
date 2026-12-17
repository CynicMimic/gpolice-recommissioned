/* Shared by both native games (shared/README.md). Immutable local audio uses reclaimable file
 * pages instead of a second anonymous copy. Linux/POSIX; Windows is deferred. */
#ifndef GP_READONLY_FILE_H
#define GP_READONLY_FILE_H
#include <stdint.h>
#include <stddef.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
typedef struct gp_readonly_file { const unsigned char *data; size_t size; } gp_readonly_file;
static inline void gp_readonly_close(gp_readonly_file *f) {
    if(f->data)munmap((void *)f->data,f->size);
    f->data=NULL;f->size=0;
}
static inline int gp_readonly_open(gp_readonly_file *out,const char *path) {
    int fd=open(path,O_RDONLY);if(fd<0)return 0;
    struct stat s;
    if(fstat(fd,&s)||!S_ISREG(s.st_mode)||s.st_size<=0||(uintmax_t)s.st_size>SIZE_MAX){
        close(fd);return 0;
    }
    size_t size=(size_t)s.st_size;
    void *p=mmap(NULL,size,PROT_READ,MAP_SHARED,fd,0);int saved=errno;close(fd);errno=saved;
    if(p==MAP_FAILED)return 0;
    gp_readonly_close(out);out->data=(const unsigned char *)p;out->size=size;return 1;
}
static inline uint16_t gp_readonly_le16(const unsigned char *p){return (uint16_t)(p[0]|(uint16_t)p[1]<<8);}
static inline uint32_t gp_readonly_le32(const unsigned char *p){return (uint32_t)gp_readonly_le16(p)|(uint32_t)gp_readonly_le16(p+2)<<16;}
static inline int16_t gp_readonly_sample(const unsigned char *p){
    uint16_t bits=gp_readonly_le16(p);int16_t sample;memcpy(&sample,&bits,sizeof sample);return sample;
}
#ifdef __cplusplus
namespace gp {
class ReadonlyFile {
    gp_readonly_file file_{};
public:
    ReadonlyFile()=default;
    ~ReadonlyFile(){gp_readonly_close(&file_);}
    ReadonlyFile(const ReadonlyFile&)=delete;
    ReadonlyFile& operator=(const ReadonlyFile&)=delete;
    ReadonlyFile(ReadonlyFile&& other) noexcept : file_(other.file_) {other.file_={};}
    ReadonlyFile& operator=(ReadonlyFile&& other) noexcept {
        if(this!=&other){gp_readonly_close(&file_);file_=other.file_;other.file_={};}return *this;
    }
    bool open(const char *path){return gp_readonly_open(&file_,path)!=0;}
    const unsigned char *data() const{return file_.data;}
    size_t size() const{return file_.size;}
};
}
#endif
#endif
