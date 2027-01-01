#pragma once
#include <windows.h>
#include <algorithm>
#include <iterator>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

// The mod's own on-screen text in the player's language. Everything is written in English in the code and looked up when
// it is painted, so records, logs, settings and tests never change with the language. A text without a translation
// stays English. Radio thread only.
namespace language {
struct Choice { const wchar_t* code; const wchar_t* row; int resource; }; // row: its line in the radio
inline constexpr Choice list[]{{L"en",L"Language: English",0},{L"fr",L"Language: Fran\u00e7ais",570},{L"es",L"Language: Espa\u00f1ol",571},
    {L"de",L"Language: Deutsch",572},{L"pt",L"Language: Portugu\u00eas",573},{L"ar",L"Language: \u0627\u0644\u0639\u0631\u0628\u064a\u0629",574}};
inline size_t selected=0;
inline std::unordered_map<std::wstring,std::wstring> table;      // lower case English -> translation
inline std::unordered_map<std::wstring,std::vector<std::wstring>> phrases; // first word -> longer texts starting with it, longest first
inline std::unordered_map<std::wstring,std::wstring> seen;

inline std::wstring lower(std::wstring_view s){std::wstring out(s);for(auto& c:out)c=towlower(c);return out;}
inline bool word(wchar_t c){return iswalnum(c)!=0 || c==L'\'';}
inline std::wstring firstWord(std::wstring_view s){size_t n=0;while(n<s.size() && word(s[n]))++n;return std::wstring(s.substr(0,n));}
inline std::wstring_view trim(std::wstring_view s){
    while(!s.empty() && s.front()==L' ')s.remove_prefix(1);
    while(!s.empty() && s.back()==L' ')s.remove_suffix(1);
    return s;
}
// One "English<tab>translation" per line, UTF-8.
inline void load(std::string_view utf8){
    table.clear();phrases.clear();seen.clear();
    const int n=MultiByteToWideChar(CP_UTF8,0,utf8.data(),int(utf8.size()),nullptr,0);
    std::wstring all(size_t((std::max)(n,0)),0);
    MultiByteToWideChar(CP_UTF8,0,utf8.data(),int(utf8.size()),all.data(),n);
    if(!all.empty() && all.front()==0xFEFF)all.erase(0,1);
    for(size_t at=0;at<all.size();){
        auto end=all.find(L'\n',at);if(end==std::wstring::npos)end=all.size();
        std::wstring_view line(all.data()+at,end-at);at=end+1;
        if(!line.empty() && line.back()==L'\r')line.remove_suffix(1);
        const auto tab=line.find(L'\t');
        if(tab==std::wstring_view::npos)continue;
        const auto key=lower(trim(line.substr(0,tab)));const auto value=trim(line.substr(tab+1));
        if(key.empty() || value.empty())continue;
        table[key]=std::wstring(value);
        // Single words only count when they stand alone. "Grant" may be somebody's name inside a sentence.
        if(key.find(L' ')!=std::wstring::npos || key.back()==L':' || key.back()==L',')phrases[firstWord(key)].push_back(key);
    }
    for(auto& entry:phrases)std::sort(entry.second.begin(),entry.second.end(),[](const auto& a,const auto& b){return a.size()>b.size();});
}
inline std::wstring cased(const std::wstring& value,std::wstring_view source){
    size_t capitals=0;
    for(auto c:source){if(iswlower(c))return value;capitals+=iswupper(c)?1:0;}
    if(capitals<2)return value;
    std::wstring out=value;CharUpperBuffW(out.data(),DWORD(out.size())); // towupper leaves accents alone
    return out;
}
inline const std::wstring* whole(std::wstring_view s){
    const auto found=table.find(lower(s));
    return found==table.end()?nullptr:&found->second;
}
// Texts are often put together: "Speed: 56 mph", "Traffic stop / AB12 / black Sadler". Known parts are translated in
// place, the longest first. Plates, names and numbers stay.
inline std::wstring pieces(std::wstring_view s){
    std::wstring out;
    const auto low=lower(s);
    auto separator=[&](size_t i){return i>=s.size() || wcschr(L"/|:;,.()[]\n",s[i])!=nullptr;};
    for(size_t i=0;i<s.size();){
        if(!word(s[i]) || (i && word(s[i-1]))){out+=s[i++];continue;}
        const auto lead=firstWord(std::wstring_view(low).substr(i));
        const std::wstring* best=nullptr;
        if(const auto group=phrases.find(lead);group!=phrases.end())
            for(const auto& key:group->second)
                if(low.compare(i,key.size(),key)==0 && (i+key.size()==s.size() || !word(s[i+key.size()]) || !word(key.back()))){best=&key;break;}
        size_t length=best?best->size():0;
        if(!best){
            // A single word between separators is a value of its own.
            size_t before=i;while(before && s[before-1]==L' ')--before;
            size_t after=i+lead.size();while(after<s.size() && s[after]==L' ')++after;
            if((!before || separator(before-1)) && separator(after))
                if(const auto found=table.find(lead);found!=table.end()){best=&found->first;length=lead.size();}
        }
        if(best){out+=cased(table[*best],s.substr(i,length));i+=length;}
        else{out.append(s.substr(i,lead.size()));i+=lead.size();}
    }
    return out;
}
inline std::wstring tr(const std::wstring& s){
    if(table.empty() || s.empty())return s;
    if(const auto known=seen.find(s);known!=seen.end())return known->second;
    if(seen.size()>4000)seen.clear();
    const auto body=trim(s);
    std::wstring out;
    if(body.empty())out=s;
    else{
        const auto* hit=whole(body);
        const auto lead=size_t(body.data()-s.data());
        out=s.substr(0,lead)+(hit?cased(*hit,body):pieces(body))+s.substr(lead+body.size());
    }
    return seen[s]=out;
}

// The renderer draws one glyph per character, left to right. Arabic letters take the shape their neighbours ask for, and
// the line is put in the order it is read: right to left, with Latin words and numbers kept as they are.
inline bool arabic(wchar_t c){return (c>=0x0600 && c<=0x06FF) || (c>=0xFE70 && c<=0xFEFC);}
struct Letter { wchar_t base,form; bool dual; }; // form: the isolated shape; final, initial and medial follow it
inline const Letter* letter(wchar_t c){
    static constexpr Letter letters[]{{0x621,0xFE80,false},{0x622,0xFE81,false},{0x623,0xFE83,false},{0x624,0xFE85,false},{0x625,0xFE87,false},
        {0x626,0xFE89,true},{0x627,0xFE8D,false},{0x628,0xFE8F,true},{0x629,0xFE93,false},{0x62A,0xFE95,true},{0x62B,0xFE99,true},
        {0x62C,0xFE9D,true},{0x62D,0xFEA1,true},{0x62E,0xFEA5,true},{0x62F,0xFEA9,false},{0x630,0xFEAB,false},{0x631,0xFEAD,false},
        {0x632,0xFEAF,false},{0x633,0xFEB1,true},{0x634,0xFEB5,true},{0x635,0xFEB9,true},{0x636,0xFEBD,true},{0x637,0xFEC1,true},
        {0x638,0xFEC5,true},{0x639,0xFEC9,true},{0x63A,0xFECD,true},{0x641,0xFED1,true},{0x642,0xFED5,true},{0x643,0xFED9,true},
        {0x644,0xFEDD,true},{0x645,0xFEE1,true},{0x646,0xFEE5,true},{0x647,0xFEE9,true},{0x648,0xFEED,false},{0x649,0xFEEF,false},{0x64A,0xFEF1,true}};
    for(const auto& l:letters)if(l.base==c)return &l;
    return nullptr;
}
inline std::wstring joined(const std::wstring& source){
    std::wstring s,out;
    for(auto c:source)if(!(c>=0x64B && c<=0x652) && c!=0x670)s+=c; // vowel marks have no place of their own here
    auto givesLeft=[&](size_t i){const auto* l=letter(s[i]);return (l && l->dual) || s[i]==0x640;};
    auto takesRight=[&](size_t i){return (letter(s[i]) && s[i]!=0x621) || s[i]==0x640;};
    bool alef=false; // the letter before was a lam that took this alef in
    for(size_t i=0;i<s.size();++i){
        if(std::exchange(alef,false))continue;
        const auto* l=letter(s[i]);
        if(!l){out+=s[i];continue;}
        const bool before=i && givesLeft(i-1) && takesRight(i);
        if(s[i]==0x644 && i+1<s.size()){
            const wchar_t next=s[i+1];
            const wchar_t pair=next==0x622?0xFEF5:next==0x623?0xFEF7:next==0x625?0xFEF9:next==0x627?0xFEFB:0;
            if(pair){out+=wchar_t(pair+(before?1:0));alef=true;continue;}
        }
        const bool after=l->dual && i+1<s.size() && takesRight(i+1);
        out+=wchar_t(l->form+(before && after?3:after?2:before?1:0));
    }
    return out;
}
inline std::wstring visual(const std::wstring& text){
    if(std::none_of(text.begin(),text.end(),arabic))return text;
    const auto s=joined(text);
    auto latin=[&](size_t i){return !arabic(s[i]) && (iswalnum(s[i])!=0);};
    auto glued=[&](size_t i){return wcschr(L"%$#+-",s[i])!=nullptr;};
    // "black Sadler (AB12)": this bracket belongs to the Latin words before it.
    auto closes=[&](size_t i){
        if(s[i]!=L')')return false;
        size_t k=i;bool inside=false;
        while(k && s[k-1]!=L'('){--k;if(arabic(s[k]))return false;inside|=latin(k);}
        if(!inside || k<2)return false;
        k-=2;if(k && s[k]==L' ')--k;
        return latin(k);
    };
    std::wstring out;
    for(size_t end=s.size();end;){
        size_t i=end-1;
        const bool sign=glued(i) && ((i && iswdigit(s[i-1])) || (i+1<s.size() && iswdigit(s[i+1])));
        if(latin(i) || sign || closes(i)){
            // Back to the start of the Latin run. Spaces and signs inside it belong to it.
            size_t start=i;
            for(size_t k=i;k--;){
                if(arabic(s[k]) || (s[k]==L' ' && s[k+1]==L' '))break; // a wide gap parts two items
                if(latin(k) || (glued(k) && k+1<s.size() && iswdigit(s[k+1])))start=k;
            }
            out.append(s,start,end-start);end=start;
            continue;
        }
        static constexpr wchar_t open[]=L"()[]{}<>",shut[]=L")(][}{><";
        const auto* mirror=s[i]?wcschr(open,s[i]):nullptr;
        out+=mirror?shut[mirror-open]:s[i];
        end=i;
    }
    return out;
}
inline std::wstring drawn(const wchar_t* text){return text?visual(tr(text)):std::wstring{};}

inline void select(size_t index,HMODULE module){
    selected=index<std::size(list)?index:0;
    table.clear();phrases.clear();seen.clear();
    if(!list[selected].resource)return;
    const auto found=FindResourceW(module,MAKEINTRESOURCEW(list[selected].resource),MAKEINTRESOURCEW(10)); // RT_RCDATA
    const auto data=found?LoadResource(module,found):nullptr;
    if(data)load({static_cast<const char*>(LockResource(data)),SizeofResource(module,found)});
    if(table.empty())selected=0;
}
inline size_t byCode(const std::wstring& code){
    for(size_t i=0;i<std::size(list);++i)if(code==list[i].code)return i;
    return 0;
}
}
