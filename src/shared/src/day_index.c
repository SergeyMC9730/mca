#include <fightable/day_index.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/* Header: magic, listing size, mtime seconds, mtime nanoseconds, then one
 * absolute offset per page. All integers are unsigned little-endian 64-bit. */
#define HEADER 32
static const char magic[] = "MCAPG001";
static int put64(FILE *f, uint64_t n) {
    unsigned char b[8];
    for (int i=0; i<8; ++i) { b[i]=(unsigned char)n; n >>= 8; }
    return fwrite(b,1,8,f)==8;
}
static int get64(FILE *f, uint64_t *n) {
    unsigned char b[8];
    if (fread(b,1,8,f)!=8) return 0;
    *n=0;
    for (int i=7; i>=0; --i) *n=(*n<<8)|b[i];
    return 1;
}
static char *suffix(const char *path, const char *ext) {
    size_t len=strlen(path);
    char *p=malloc(len+strlen(ext)+1);
    if (p) { memcpy(p,path,len); strcpy(p+len,ext); }
    return p;
}
#if defined(__APPLE__)
#define MTIME st_mtimespec
#else
#define MTIME st_mtim
#endif
int mca_build_pages(const char *listing) {
    int ok=0, tmp_created=0;
    struct stat st,end;
    char *dest=suffix(listing,".pages"), *tmp=suffix(listing,".pages.XXXXXX");
    FILE *in=fopen(listing,"rb"), *out=NULL;
    if (!in || !dest || !tmp || fstat(fileno(in),&st) || !S_ISREG(st.st_mode)) goto done;
    int fd=mkstemp(tmp);
    if (fd<0) goto done;
    tmp_created=1;
    out=fdopen(fd,"wb");
    if (!out) { close(fd); goto done; }
    if (fwrite(magic,1,8,out)!=8 || !put64(out,st.st_size) || !put64(out,st.MTIME.tv_sec) || !put64(out,st.MTIME.tv_nsec)) goto done;
    uint64_t pos=0, rows=0;
    int start=1;
    unsigned char buf[16384];
    size_t n;
    while ((n=fread(buf,1,sizeof(buf),in))!=0) {
        for (size_t i=0; i<n; ++i,++pos) {
            if (start && rows++ % MCA_PAGE_ROWS == 0 && !put64(out,pos)) goto done;
            start=buf[i]=='\n';
        }
    }
    if (ferror(in) || fstat(fileno(in),&end) || pos!=(uint64_t)st.st_size ||
        end.st_size!=st.st_size || end.MTIME.tv_sec!=st.MTIME.tv_sec || end.MTIME.tv_nsec!=st.MTIME.tv_nsec) goto done;
    /* Never make the sidecar more readable than the listing. */
    if (fchmod(fd,st.st_mode & 0666)) goto done;
    if (fclose(out)) { out=NULL; goto done; }
    out=NULL;
    ok=rename(tmp,dest)==0;
 done:
    if (out) fclose(out);
    if (in) fclose(in);
    if (tmp_created && !ok) unlink(tmp);
    free(tmp); free(dest);
    return ok;
}

static FILE *open_index(FILE *listing, const char *path, uint64_t *pages, uint64_t *bytes) {
    char *name=suffix(path,".pages");
    FILE *idx=name ? fopen(name,"rb") : NULL;
    free(name);
    if (!idx) return NULL;
    struct stat st,is;
    char tag[8]; uint64_t sz,t,ns;
    if (fstat(fileno(listing),&st) || fstat(fileno(idx),&is) || is.st_size<HEADER ||
        (is.st_size-HEADER)%8 || fread(tag,1,8,idx)!=8 || memcmp(tag,magic,8) ||
        !get64(idx,&sz) || !get64(idx,&t) || !get64(idx,&ns) || sz!=(uint64_t)st.st_size ||
        t!=(uint64_t)st.MTIME.tv_sec || ns!=(uint64_t)st.MTIME.tv_nsec) { fclose(idx); return NULL; }
    *pages=(is.st_size-HEADER)/8; *bytes=sz;
    if ((!*pages)!=(!sz)) { fclose(idx); return NULL; }
    return idx;
}
static int offset_at(FILE *idx, uint64_t i, uint64_t bytes, uint64_t *offset) {
    return !fseeko(idx,(off_t)(HEADER+8*i),SEEK_SET) && get64(idx,offset) && *offset<bytes && (i || !*offset);
}
int mca_seek_page(FILE *fp, const char *path, uint64_t page) {
    if (!page) return 0;
    if (page==1) return !fseeko(fp,0,SEEK_SET);
    uint64_t pages,bytes,pos;
    FILE *idx=open_index(fp,path,&pages,&bytes);
    if (idx) {
        int valid=page>pages || offset_at(idx,page-1,bytes,&pos);
        fclose(idx);
        if (valid) return page>pages ? !fseeko(fp,0,SEEK_END) : !fseeko(fp,(off_t)pos,SEEK_SET);
    }
    if (fseeko(fp,0,SEEK_SET)) return 0;
    char *line=NULL; size_t cap=0; unsigned rows=0;
    while (page>1 && getline(&line,&cap,fp)>=0) {
        if (++rows==MCA_PAGE_ROWS) { --page; rows=0; }
    }
    free(line);
    return !ferror(fp);
}
uint64_t mca_context_page(FILE *fp, const char *path, uint64_t target) {
    uint64_t pages,bytes,pos=0,page=1;
    FILE *idx=open_index(fp,path,&pages,&bytes);
    if (idx) {
        if (target>=bytes) { fclose(idx); return 0; }
        uint64_t lo=0,hi=pages;
        while (lo<hi) {
            uint64_t mid=lo+(hi-lo)/2,off;
            if (!offset_at(idx,mid,bytes,&off)) { pos=0; page=1; break; }
            if (off<=target) { lo=mid+1; page=lo; pos=off; } else hi=mid;
        }
        fclose(idx);
    }
    if (fseeko(fp,(off_t)pos,SEEK_SET)) return 0;
    char *line=NULL; size_t cap=0; ssize_t n; uint64_t result=0; unsigned rows=0;
    while (pos<=target && (n=getline(&line,&cap,fp))>=0) {
        if (pos==target) { result=page; break; }
        pos+=(uint64_t)n;
        if (++rows==MCA_PAGE_ROWS) { ++page; rows=0; }
    }
    free(line); return result;
}
