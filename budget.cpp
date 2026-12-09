#include <charconv>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>
using u64 = std::uint64_t;
static void check(bool ok,const std::string& msg){if(!ok)throw std::runtime_error(msg);}
static u64 number(const std::string& s){
    u64 v=0; const auto end=s.data()+s.size();
    auto r=std::from_chars(s.data(),end,v);
    check(r.ec==std::errc{} && r.ptr==end,"expected an unsigned 64-bit integer");
    return v;
}
static void add(u64& x,u64 y){check(y<=std::numeric_limits<u64>::max()-x,"total exceeds unsigned 64-bit range");x+=y;}
static std::vector<std::string> split(const std::string& s,char d){
    std::vector<std::string> parts; std::size_t i=0;
    for(;;){auto j=s.find(d,i);parts.push_back(s.substr(i,j-i));if(j==s.npos)return parts;i=j+1;}
}
static bool token(const std::string& s,bool path){
    if(s.empty())return false;
    for(char c:s)if(!(c>='a'&&c<='z')&&!(c>='A'&&c<='Z')&&!(c>='0'&&c<='9')&&c!='_'&&c!='-'&&!(path&&(c=='/'||c=='.')))return false;
    if(path)for(const auto& p:split(s,'/'))if(p.empty()||p==".."||p==".")return false;
    return true;
}
struct Blob{u64 size;bool ready;};
int main(int argc,char** argv){
    try{
        check(argc==5,"usage: budget MANIFEST TARGET MAX_BYTES MAX_FILES");
        const std::string target=argv[2];
        check(token(target,false),"invalid target");
        const auto maxBytes=number(argv[3]),maxFiles=number(argv[4]);
        std::ifstream in(argv[1]);check(bool(in),"cannot read manifest");
        // Each snapshot retains its own ordered delta; unrelated branches never contribute objects.
        struct Snapshot{std::string parent;std::map<std::string,std::string> edits;std::set<std::string> ready;};
        std::map<std::string,Snapshot> snaps;std::map<std::string,Blob> blobs;
        std::string current,line;std::size_t lineNo=0;
        while(std::getline(in,line)){
            ++lineNo;
            try{
                check(lineNo<=100000&&line.size()<=8192,"manifest limit exceeded");
                if(!line.empty()&&line.back()=='\r')line.pop_back();
                if(line.empty()||line[0]=='#')continue;
                const auto f=split(line,'\t');
                if(f[0]=="S"){
                    check(f.size()==3&&token(f[1],false)&&f[1]!="-"&&(f[2]=="-"||snaps.count(f[2])),"S requires an ID and an earlier parent or -");
                    check(snaps.emplace(f[1],Snapshot{f[2],{}, {}}).second,"duplicate snapshot");
                    current=f[1];continue;
                }
                check(!current.empty(),"missing S record");
                auto& snap=snaps.at(current);
                if(f[0]=="D"){
                    check(f.size()==2&&token(f[1],true),"invalid D path");
                    check(snap.edits.emplace(f[1],"").second,"duplicate path edit");
                    continue;
                }
                check(f[0]=="F"&&f.size()==5&&token(f[1],true)&&(f[4]=="ready"||f[4]=="missing"),"expected F path sha256 bytes ready|missing");
                check(f[2].size()==64&&f[2].find_first_not_of("0123456789abcdef")==std::string::npos,"invalid SHA-256");
                const auto n=number(f[3]);const bool ready=f[4]=="ready";
                auto b=blobs.emplace(f[2],Blob{n,false});
                check(b.first->second.size==n,"same SHA-256 has inconsistent size");
                check(snap.edits.emplace(f[1],f[2]).second,"duplicate path edit");
                if(ready)snap.ready.insert(f[2]);
            }catch(const std::exception& e){throw std::runtime_error("line "+std::to_string(lineNo)+": "+e.what());}
        }
        check(!in.bad()&&snaps.count(target),"read failed or target not found");
        std::vector<const Snapshot*> chain;
        for(auto id=target;id!="-";id=snaps.at(id).parent)chain.push_back(&snaps.at(id));
        std::map<std::string,std::string> files;
        for(auto it=chain.rbegin();it!=chain.rend();++it){
            for(const auto& [path,hash]:(*it)->edits){
                if(hash.empty())check(files.erase(path)==1,"delete of unknown inherited path: "+path);
                else files[path]=hash;
            }
            for(const auto& hash:(*it)->ready)blobs.at(hash).ready=true;
        }
        std::set<std::string> unique;std::vector<std::string> missing;
        u64 finalBytes=0,stageBytes=0,peakBytes=0,peakFiles=0;
        for(const auto& [path,hash]:files){
            for(auto p=path.find('/');p!=std::string::npos;p=path.find('/',p+1))check(!files.count(path.substr(0,p)),"file/directory conflict: "+path);
            auto& b=blobs.at(hash);add(finalBytes,b.size);
            if(unique.insert(hash).second)add(stageBytes,b.size);
            if(!b.ready)missing.push_back(path);
        }
        add(peakBytes,finalBytes);add(peakBytes,stageBytes);
        add(peakFiles,files.size());add(peakFiles,unique.size());
        std::cout<<"snapshot\t"<<target<<"\nfinal_files\t"<<files.size()<<"\nfinal_bytes\t"<<finalBytes
                 <<"\nstage_files\t"<<unique.size()<<"\nstage_bytes\t"<<stageBytes
                 <<"\npeak_files\t"<<peakFiles<<"\npeak_bytes\t"<<peakBytes
                 <<"\nfile_budget\t"<<(peakFiles<=maxFiles?"fit":"exceeded")
                 <<"\nbyte_budget\t"<<(peakBytes<=maxBytes?"fit":"exceeded")<<"\n";
        for(const auto& m:missing)std::cout<<"missing\t"<<m<<'\n';
        return missing.empty()&&peakFiles<=maxFiles&&peakBytes<=maxBytes?0:1;
    }catch(const std::exception& e){std::cerr<<"error: "<<e.what()<<'\n';return 2;}
}
