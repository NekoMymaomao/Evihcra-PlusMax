// plusmax.cpp —— 单文件自包含的 DEFLATE 膨胀参考实现（Plus≈500% / Max≈10000%）
//
// 思路来自 github.com/Henglie/Evihcra：膨胀来自【极其低效但完全符合 RFC1951 的
// DEFLATE 编码】，不填充无效数据；产物是标准 ZIP，任何解压软件都能直接还原原文件。
//
//   - 每个 Huffman 块用最宽动态表头：256 个字面量 15-bit、块结束符 15-bit，
//     286 个字面量/长度码长 + 30 个距离码长 + 19 个 code-length code 全按最宽写出；
//   - 每个源字节用一个 15-bit 字面量码；
//   - 由目标体积反解块数 k = round((target_bits - D*15) / overhead)；
//   - 目标体积叠加 ±5% 抖动，倍率大致满足但不精确。
//
// 合规性：
//   - 文件名 general purpose flag 置 bit 11（UTF-8），中文文件名不乱码；
//   - 超过 4 GiB 自动写 ZIP64（本地头 / 中央目录 extra + ZIP64 EOCD + 定位器）；
//   - 流式写盘、内存恒定，文件大小与内存无关。

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <ctime>
#include <vector>
#include <cmath>
#include <algorithm>
#include <string>
#include "zlib.h"

#ifdef ANDROID
#include <jni.h>
#endif

struct Result { uint64_t original=0, archive=0; double ratio=0; int ok=1; };

static uint32_t rnd(uint64_t& s){
    s ^= s>>12; s ^= s<<25; s ^= s>>27;
    return (uint32_t)((s * 2685821657736338717ULL) >> 32);
}
static void put16(uint8_t* p, uint16_t v){ p[0]=(uint8_t)v; p[1]=(uint8_t)(v>>8); }
static void put32(uint8_t* p, uint32_t v){ p[0]=(uint8_t)v; p[1]=(uint8_t)(v>>8); p[2]=(uint8_t)(v>>16); p[3]=(uint8_t)(v>>24); }
static void put64(uint8_t* p, uint64_t v){ for(int i=0;i<8;++i) p[i]=(uint8_t)(v>>(8*i)); }
static uint16_t get16(const uint8_t* p){ return (uint16_t)(p[0]|((uint16_t)p[1]<<8)); }
static uint32_t get32(const uint8_t* p){ return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24); }
static uint64_t get64(const uint8_t* p){ uint64_t v=0; for(int i=0;i<8;++i) v|=(uint64_t)p[i]<<(8*i); return v; }

static std::string baseName(const char* path){
    std::string s(path ? path : "src.bin");
    size_t p=s.find_last_of("/\\");
    if(p!=std::string::npos) s=s.substr(p+1);
    if(s.empty()) s="src.bin";
    return s;
}

// ---------- canonical Huffman 码（DEFLATE 以位反转传送）----------
struct Code { unsigned value=0, size=0; };
static std::vector<Code> codes(const std::vector<unsigned>& lengths){
    unsigned counts[16]={}, next[16]={};
    for(auto n:lengths) if(n) ++counts[n];
    unsigned code=0;
    for(unsigned n=1;n<=15;++n){ code=(code+counts[n-1])<<1; next[n]=code; }
    std::vector<Code> res; res.reserve(lengths.size());
    for(auto n:lengths){
        unsigned v=n?next[n]++:0, rev=0;
        for(unsigned j=0;j<n;++j){ rev=(rev<<1)|(v&1); v>>=1; }
        res.push_back({rev,n});
    }
    return res;
}

// ---------- 带缓冲的 LSB-first 位写入器（输出到 FILE*）----------
struct BitWriter {
    FILE* f; std::vector<uint8_t> out; uint64_t buf=0; unsigned cnt=0;
    uint64_t bytes=0; bool bad=false;
    explicit BitWriter(FILE* fp):f(fp){ out.reserve(1<<16); }
    ~BitWriter(){ flush(); }
    void flush(){ if(!out.empty()){ if(fwrite(out.data(),1,out.size(),f)!=out.size()) bad=true; out.clear(); } }
    void raw(uint32_t v,unsigned bits){
        buf |= (uint64_t)v<<cnt; cnt+=bits;
        while(cnt>=8){
            out.push_back((uint8_t)buf); ++bytes;
            buf>>=8; cnt-=8;
            if(out.size()>= (1<<16)) flush();
        }
    }
    void put(const Code& c){ raw(c.value,c.size); }
    void bitstring(const std::vector<uint8_t>& b,unsigned bits){
        unsigned at=0;
        while(bits>=32){ uint32_t v=(uint32_t)b[at]|((uint32_t)b[at+1]<<8)|((uint32_t)b[at+2]<<16)|((uint32_t)b[at+3]<<24); raw(v,32); at+=4; bits-=32; }
        while(bits>=8){ raw(b[at++],8); bits-=8; }
        if(bits) raw(b[at]&((1u<<bits)-1),bits);
    }
    void finish(){ if(cnt){ out.push_back((uint8_t)buf); ++bytes; cnt=0; buf=0; } flush(); }
};

// ---------- 生成 Huffman 表头的内存位写入器 ----------
struct MemBits {
    std::vector<uint8_t> out; uint64_t buf=0; unsigned cnt=0;
    void raw(uint32_t v,unsigned bits){
        buf |= (uint64_t)v<<cnt; cnt+=bits;
        while(cnt>=8){ out.push_back((uint8_t)buf); buf>>=8; cnt-=8; }
    }
};

// ---------- 最宽动态 Huffman 表 ----------
struct Book {
    std::vector<unsigned> lengths, distances{1}, cl;
    std::vector<Code> literals, meta;
    unsigned overhead=0, header_bits=0;
    std::vector<uint8_t> header;
    Book(): lengths(256,15), cl(19,5){
        lengths.push_back(15);                       // 块结束符
        const unsigned room=32768-257;
        for(unsigned n=1;n<=15;++n) if(room&(1u<<(15-n))) lengths.push_back(n);
        lengths.resize(286,0);
        distances.assign(30,5); distances[0]=distances[1]=4;
        for(unsigned i=0;i<16;++i) cl[i]=7;
        cl[16]=1; cl[17]=2; cl[18]=3;
        literals=codes(lengths); meta=codes(cl);
        overhead=3+5+5+4+19*3+lengths[256];
        for(auto n:lengths) overhead+=meta[n].size;
        for(auto n:distances) overhead+=meta[n].size;
        MemBits m;
        m.raw(2,2);                                   // BTYPE=10 动态 Huffman
        m.raw((unsigned)(lengths.size()-257),5);      // HLIT
        m.raw((unsigned)(distances.size()-1),5);      // HDIST
        m.raw(15,4);                                  // HCLEN=19
        const unsigned order[]={16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
        for(unsigned s:order) m.raw(cl[s],3);
        for(unsigned l:lengths) m.raw(meta[l].value,meta[l].size);
        for(unsigned l:distances) m.raw(meta[l].value,meta[l].size);
        if(m.cnt) m.out.push_back((uint8_t)m.buf);
        header_bits=overhead-1-lengths[256];          // 去掉 BFINAL 与块结束符
        header=m.out;
    }
};
static const Book& fat(){ static const Book b; return b; }

static const uint32_t U32MAX=0xFFFFFFFFu;
static const uint16_t U16MAX=0xFFFFu;

static int64_t ftell64(FILE* f){
#if defined(_WIN32)
    return _ftelli64(f);
#else
    return ftello(f);
#endif
}
static int fseek64(FILE* f,int64_t off,int whence){
#if defined(_WIN32)
    return _fseeki64(f,off,whence);
#else
    return fseeko(f,off,whence);
#endif
}

// ---------- 生成标准 ZIP ----------
static Result generate(const char* srcPath,const char* outPath,uint32_t times){
    Result res;
    if(times<2) times=5;
    if(times>60000) times=60000;
    FILE* f=fopen(srcPath,"rb"); if(!f) return res;
    if(fseek64(f,0,SEEK_END)!=0){fclose(f);return res;}
    int64_t sz=ftell64(f);
    if(sz<=0){fclose(f);return res;}
    uint64_t D=(uint64_t)sz;
    rewind(f);

    std::string name=baseName(srcPath);
    uint16_t L=(uint16_t)std::min<size_t>(name.size(),0xFFFF);

    uint64_t gseed=(uint64_t)time(nullptr)*1000003ULL ^ (uint64_t)clock() ^ (uint64_t)(uintptr_t)name.data();
    double jitter=0.95+((rnd(gseed)%1000)/1000.0)*0.10;
    uint64_t target=(uint64_t)((double)D*(double)times*jitter);

    const Book& bk=fat();
    long double bits=(long double)target*8.0L-(long double)D*15.0L;
    uint64_t k=1;
    if(bits>0) k=(uint64_t)std::round(bits/(long double)bk.overhead);
    if(k<1) k=1;
    if(k>D) k=D;

    // 流式 CRC（不占大内存）
    uint32_t crc=crc32(0L,Z_NULL,0);
    std::vector<uint8_t> buf(1<<20);
    size_t n;
    while((n=fread(buf.data(),1,buf.size(),f))>0) crc=(uint32_t)crc32(crc,buf.data(),(uInt)n);
    rewind(f);

    FILE* out=fopen(outPath,"wb"); if(!out){fclose(f);return res;}

    // 预估是否需要 ZIP64（留 2% 余量 + 表头开销）
    uint64_t est=(uint64_t)((double)target*1.02)+65536+4096;
    bool needZ64=(D>=U32MAX)||(est>=U32MAX);
    uint16_t flags=0x0800; // UTF-8 文件名

    uint8_t lh[30]; memset(lh,0,sizeof(lh));
    put32(lh+0,0x04034b50);
    put16(lh+4,needZ64?45:20); put16(lh+6,flags);
    put16(lh+8,8);
    put32(lh+14,crc);
    put32(lh+18,needZ64?U32MAX:0);
    put32(lh+22,needZ64?U32MAX:(uint32_t)D);
    put16(lh+26,L); put16(lh+28,needZ64?20:0);
    if(fwrite(lh,1,30,out)!=30 || fwrite(name.data(),1,L,out)!=L){fclose(f);fclose(out);return res;}
    int64_t lhExtraPos=ftell64(out);
    if(needZ64){
        uint8_t ex[20]; memset(ex,0,sizeof(ex));
        put16(ex,0x0001); put16(ex+2,16); put64(ex+4,D); put64(ex+12,0);
        if(fwrite(ex,1,20,out)!=20){fclose(f);fclose(out);return res;}
    }
    int64_t dataStart=ftell64(out);

    // 流式写 DEFLATE
    BitWriter w(out);
    std::vector<uint8_t> in(1<<20);
    size_t inLen=0, inPos=0;
    uint64_t pos=0;
    uint64_t q=D/k, r=D%k;
    for(uint64_t blk=0;blk<k && !w.bad;++blk){
        w.raw(blk+1==k?1u:0u,1);
        w.bitstring(bk.header,bk.header_bits);
        uint64_t left=q+(blk<r?1:0);
        for(uint64_t i=0;i<left;++i){
            if(inPos>=inLen){
                size_t want=(size_t)std::min<uint64_t>(in.size(),D-pos);
                inLen=fread(in.data(),1,want,f);
                inPos=0;
                if(inLen==0){ w.bad=true; break; }
            }
            w.put(bk.literals[in[inPos++]]);
            ++pos;
        }
        w.put(bk.literals[256]);
    }
    w.finish();
    fclose(f);
    if(w.bad){fclose(out);return res;}

    int64_t afterData=ftell64(out);
    uint64_t csize=(uint64_t)(afterData-dataStart);

    // 回填本地头 csize 与 ZIP64 extra 的 csize
    fseek64(out,18,SEEK_SET);
    { uint8_t t[4]; put32(t,needZ64?U32MAX:(uint32_t)csize); fwrite(t,1,4,out); }
    if(needZ64 && lhExtraPos>=0){
        fseek64(out,lhExtraPos+12,SEEK_SET);
        uint8_t t[8]; put64(t,csize); fwrite(t,1,8,out);
    }
    fseek64(out,afterData,SEEK_SET);

    uint64_t cdOff=(uint64_t)afterData;
    uint16_t cdExtraLen=needZ64?28:0;
    uint64_t cdSize=46+(uint64_t)cdExtraLen+L;
    bool needEocd64=(cdOff>=U32MAX)||(cdSize>=U32MAX);

    // 中央目录
    uint8_t cd[46]; memset(cd,0,sizeof(cd));
    put32(cd+0,0x02014b50);
    put16(cd+4,needZ64?45:20); put16(cd+6,needZ64?45:20);
    put16(cd+8,flags); put16(cd+10,8);
    put32(cd+16,crc);
    put32(cd+20,needZ64?U32MAX:(uint32_t)csize);
    put32(cd+24,needZ64?U32MAX:(uint32_t)D);
    put16(cd+28,L); put16(cd+30,cdExtraLen); put16(cd+32,0);
    put32(cd+42,0);
    if(fwrite(cd,1,46,out)!=46){fclose(out);return res;}
    if(needZ64){
        uint8_t ex[28]; memset(ex,0,sizeof(ex));
        put16(ex,0x0001); put16(ex+2,24);
        put64(ex+4,D); put64(ex+12,csize); put64(ex+20,0);
        if(fwrite(ex,1,28,out)!=28){fclose(out);return res;}
    }
    if(fwrite(name.data(),1,L,out)!=L){fclose(out);return res;}

    // ZIP64 EOCD + 定位器
    if(needEocd64){
        int64_t z64off=ftell64(out);
        uint8_t z[56]; memset(z,0,sizeof(z));
        put32(z+0,0x06064b50); put64(z+4,44);
        put16(z+12,45); put16(z+14,45);
        put32(z+16,0); put32(z+20,0);
        put64(z+24,1); put64(z+32,1);
        put64(z+40,cdSize); put64(z+48,cdOff);
        fwrite(z,1,56,out);
        uint8_t loc[20]; memset(loc,0,sizeof(loc));
        put32(loc+0,0x07064b50); put32(loc+4,0);
        put64(loc+8,(uint64_t)z64off); put32(loc+16,1);
        fwrite(loc,1,20,out);
    }
    // EOCD
    uint8_t eo[22]; memset(eo,0,sizeof(eo));
    put32(eo+0,0x06054b50);
    put16(eo+8,1); put16(eo+10,1);
    put32(eo+12,needEocd64?U32MAX:(uint32_t)cdSize);
    put32(eo+16,needEocd64?U32MAX:(uint32_t)cdOff);
    fwrite(eo,1,22,out);

    int64_t total=ftell64(out);
    fclose(out);
    res.original=D; res.archive=(uint64_t)total; res.ratio=(double)total/(double)D; res.ok=0;
    return res;
}

// 从 extra field 中按 header id 找 ZIP64 数据
static const uint8_t* findExtra(const uint8_t* ex,uint32_t len,uint16_t id,uint32_t* outLen){
    uint32_t p=0;
    while(p+4<=len){
        uint16_t hid=get16(ex+p), sz=get16(ex+p+2);
        if(p+4+sz>len) break;
        if(hid==id){ *outLen=sz; return ex+p+4; }
        p+=4+sz;
    }
    return nullptr;
}

// ---------- 标准解压（raw inflate），支持 ZIP64 ----------
static int restore(const char* pkgPath,const char* outPath){
    FILE* f=fopen(pkgPath,"rb"); if(!f) return -1;
    if(fseek64(f,0,SEEK_END)!=0){fclose(f);return -2;}
    int64_t fsz=ftell64(f); int64_t e=-1;
    for(int64_t p=fsz-22;p>=0 && p>fsz-66000;--p){
        if(fseek64(f,p,SEEK_SET)!=0) break;
        uint8_t s[4]; if(fread(s,1,4,f)==4 && get32(s)==0x06054b50){e=p;break;}
    }
    if(e<0){fclose(f);return -3;}

    uint16_t nTotal;
    uint32_t cdSize32,cdOff32;
    fseek64(f,e+8,SEEK_SET);
    { uint8_t b[8]; if(fread(b,1,8,f)!=8){fclose(f);return -4;} nTotal=get16(b+2); cdSize32=get32(b+4); }
    fseek64(f,e+16,SEEK_SET);
    { uint8_t b[4]; if(fread(b,1,4,f)!=4){fclose(f);return -5;} cdOff32=get32(b); }

    uint64_t cdOff=cdOff32;
    if(cdOff32==U32MAX || cdSize32==U32MAX || nTotal==U16MAX){
        // 找 ZIP64 EOCD 定位器（EOCD 前 20 字节）
        int64_t loc=e-20;
        if(loc<0){fclose(f);return -6;}
        fseek64(f,loc,SEEK_SET);
        uint8_t l[20]; if(fread(l,1,20,f)!=20 || get32(l)!=0x07064b50){fclose(f);return -7;}
        int64_t zoff=(int64_t)get64(l+8);
        fseek64(f,zoff,SEEK_SET);
        uint8_t z[56]; if(fread(z,1,56,f)!=56 || get32(z)!=0x06064b50){fclose(f);return -8;}
        cdOff=get64(z+48);
    }

    fseek64(f,(int64_t)cdOff,SEEK_SET);
    std::vector<uint8_t> cd(46);
    if(fread(cd.data(),1,46,f)!=46 || get32(cd.data())!=0x02014b50){fclose(f);return -9;}
    uint16_t method=get16(cd.data()+10);
    uint32_t csize32=get32(cd.data()+20), usize32=get32(cd.data()+24);
    uint32_t lhOff32=get32(cd.data()+42);
    uint16_t el=get16(cd.data()+30);
    std::vector<uint8_t> extra(el);
    if(el && fread(extra.data(),1,el,f)!=el){fclose(f);return -10;}
    uint64_t csize=csize32, usize=usize32, lhOff=lhOff32;
    if(csize32==U32MAX || usize32==U32MAX || lhOff32==U32MAX){
        uint32_t zl=0; const uint8_t* z=findExtra(extra.data(),el,0x0001,&zl);
        if(!z){fclose(f);return -11;}
        uint32_t pos=0;
        if(usize32==U32MAX){ if(pos+8>zl){fclose(f);return -12;} usize=get64(z+pos); pos+=8; }
        if(csize32==U32MAX){ if(pos+8>zl){fclose(f);return -13;} csize=get64(z+pos); pos+=8; }
        if(lhOff32==U32MAX){ if(pos+8>zl){fclose(f);return -14;} lhOff=get64(z+pos); }
    }
    if(method!=8){fclose(f);return -15;}

    fseek64(f,(int64_t)lhOff,SEEK_SET);
    uint8_t lh[30]; if(fread(lh,1,30,f)!=30 || get32(lh)!=0x04034b50){fclose(f);return -16;}
    uint16_t lnl=get16(lh+26), lel=get16(lh+28);
    fseek64(f,lnl+lel,SEEK_CUR);

    FILE* out=fopen(outPath,"wb"); if(!out){fclose(f);return -17;}
    std::vector<uint8_t> comp(1<<20), plain(1<<20);
    z_stream zs; memset(&zs,0,sizeof(zs));
    if(inflateInit2(&zs,-15)!=Z_OK){fclose(f);fclose(out);return -18;}
    uint64_t totalIn=0,totalOut=0; int zr=Z_OK;
    while(totalIn<csize && zr==Z_OK){
        size_t want=(size_t)std::min<uint64_t>(comp.size(),csize-totalIn);
        size_t got=fread(comp.data(),1,want,f);
        if(got==0) break;
        totalIn+=got;
        zs.next_in=comp.data(); zs.avail_in=(uInt)got;
        do{
            zs.next_out=plain.data(); zs.avail_out=(uInt)plain.size();
            zr=inflate(&zs,Z_NO_FLUSH);
            size_t made=plain.size()-zs.avail_out;
            if(made){ if(fwrite(plain.data(),1,made,out)!=made){zr=Z_MEM_ERROR;break;} totalOut+=made; }
        }while(zs.avail_in>0 && zr==Z_OK);
    }
    if(zr!=Z_STREAM_END && totalOut<usize){ zr=inflate(&zs,Z_FINISH); }
    inflateEnd(&zs);
    fclose(out); fclose(f);
    if(totalOut!=usize) return -19;
    return 0;
}

#ifdef ANDROID
extern "C" JNIEXPORT jstring JNICALL
Java_com_evihcra_plusmax_MainActivity_generate(JNIEnv* env,jobject thiz,jstring jsrc,jstring jout,jint times){
    (void)thiz;
    const char* src=env->GetStringUTFChars(jsrc,nullptr);
    const char* out=env->GetStringUTFChars(jout,nullptr);
    Result r=generate(src,out,(uint32_t)times);
    env->ReleaseStringUTFChars(jsrc,src); env->ReleaseStringUTFChars(jout,out);
    char b[160]; snprintf(b,sizeof(b),"%.3f,%llu,%llu,%d",r.ratio,(unsigned long long)r.archive,(unsigned long long)r.original,r.ok);
    return env->NewStringUTF(b);
}
extern "C" JNIEXPORT jstring JNICALL
Java_com_evihcra_plusmax_MainActivity_restore(JNIEnv* env,jobject thiz,jstring jpkg,jstring jout){
    (void)thiz;
    const char* pkg=env->GetStringUTFChars(jpkg,nullptr);
    const char* out=env->GetStringUTFChars(jout,nullptr);
    int r=restore(pkg,out);
    env->ReleaseStringUTFChars(jpkg,pkg); env->ReleaseStringUTFChars(jout,out);
    char b[32]; snprintf(b,sizeof(b),"%d",r);
    return env->NewStringUTF(b);
}
#else
int main(int argc,char** argv){
    if(argc>=4 && strcmp(argv[1],"-r")==0){
        int r=restore(argv[2],argv[3]);
        printf("restore: %s\n", r==0?"OK":"FAILED");
        return r;
    }
    if(argc<4){ printf("usage: %s <src> <out.zip> <times: 5=500%%,100=10000%%>\n",argv[0]); return 1; }
    uint32_t times=(uint32_t)strtoul(argv[3],nullptr,10);
    Result r=generate(argv[1],argv[2],times);
    printf("original=%llu archive=%llu ratio=%.4f (%.1f%%) ok=%d\n",
           (unsigned long long)r.original,(unsigned long long)r.archive,r.ratio,r.ratio*100,r.ok);
    return r.ok;
}
#endif
