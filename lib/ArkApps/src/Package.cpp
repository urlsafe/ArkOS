#include "Package.h"
#include <cJSON.h>
#include <string.h>

namespace Desk {
Profile active{};
namespace {
template<size_t N> bool field(const char* s, size_t n, char (&dest)[N], bool slug=false) {
    if (!n || n>=N || *s==' ' || s[n-1]==' ') return false;
    for (size_t i=0; i<n; ++i) {
        char c=s[i];
        if ((c>='a'&&c<='z') || (c>='0'&&c<='9') || (i && c=='-')) continue;
        if (slug || !((c>='A'&&c<='Z') || c==' ' || c=='_' || c=='.')) return false;
    }
    memcpy(dest,s,n); dest[n]=0;
    return true;
}
cJSON* get(cJSON* obj,const char* name) {return cJSON_GetObjectItemCaseSensitive(obj,name);}
const char* text(cJSON* obj,const char* name) {
    auto value=get(obj,name);
    return cJSON_IsString(value)?value->valuestring:"";
}
} // namespace

bool parse(const char* data,size_t size,Profile& result,bool app) {
    const char* prefix=app?"-- ArkApp/1|":"-- ArkOS/2|";
    size_t len=strlen(prefix);
    if (!data || size<=len+1 || size>(app?MaxApp:MaxFile) || memcmp(data,prefix,len)) return false;
    const char* id=data+len;
    const char* end=static_cast<const char*>(memchr(id,'\n',size-(id-data)));
    if (!end || end==id || end==data+size-1 || memchr(data,0,size)) return false;
    if (end[-1]=='\r') --end;
    auto sep=static_cast<const char*>(memchr(id,'|',end-id));
    if (!sep) return false;
    auto last=static_cast<const char*>(memchr(sep+1,'|',end-sep-1));
    Profile p{};
    if (!last || !field(id,sep-id,p.id,true) || !field(sep+1,last-sep-1,p.name) ||
        !field(last+1,end-last-1,p.author)) return false;
    result=p;
    return true;
}

const Item* Catalog::find(const char* id) const {
    for (unsigned i=0;i<count;++i) if (!strcmp(id,items[i].id)) return &items[i];
    return nullptr;
}
bool catalog(const char* data,size_t size,Catalog& result,bool app) {
    result.count=0;
    if (!data || !size || size>MaxIndex) return false;
    int depth=0,fields=0;
    for (size_t i=0;i<size;++i) {
        unsigned char c=data[i];
        if ((c<32 && c!='\r' && c!='\n' && c!='\t') || c>126 || c=='\\') return false;
        if ((c=='[' || c=='{') && ++depth>2) return false;
        if ((c==']' || c=='}') && --depth<0) return false;
        if (c==',' && ++fields>80) return false;
    }
    const char* end=nullptr;
    struct Doc { cJSON* root; ~Doc(){cJSON_Delete(root);} } doc{cJSON_ParseWithLengthOpts(data,size,&end,false)};
    if (depth || !cJSON_IsArray(doc.root)) return false;
    while (end<data+size && *end<=' ') ++end;
    const int count=cJSON_GetArraySize(doc.root);
    if (end!=data+size || count<1 || count>int(MaxItems)) return false;
    for (int i=0;i<count;++i) {
        auto o=cJSON_GetArrayItem(doc.root,i);
        auto& entry=result.items[i];
        const auto bytes=get(o,"bytes");
        const char *hash=text(o,"sha256"), *id=text(o,"id"), *name=text(o,"name"), *author=text(o,"author");
        if (!cJSON_IsObject(o) || cJSON_GetArraySize(o)!=5 || !field(id,strlen(id),entry.id,true) ||
            !field(name,strlen(name),entry.name) || !field(author,strlen(author),entry.author) ||
            result.find(id) || strlen(hash)!=64 || strspn(hash,"0123456789abcdef")!=64 || !cJSON_IsNumber(bytes) ||
            bytes->valueint<=0 || bytes->valueint>int(app?MaxApp:MaxFile) || bytes->valuedouble!=bytes->valueint) return false;
        entry.bytes=bytes->valueint;
        memcpy(entry.sha,hash,65);
        ++result.count;
    }
    return app || (result.find("aurora") && result.find("minimalaurora"));
}
bool matches(const Item& item,const Profile& p,size_t size,const char* hash) {
    return item.bytes==size && !strcmp(item.id,p.id) && !strcmp(item.name,p.name) &&
           !strcmp(item.author,p.author) && !strcmp(item.sha,hash);
}
} // namespace Desk
