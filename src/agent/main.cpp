#include "undertow/session.hpp"
#include "undertow/island.hpp"
#include <nlohmann/json.hpp>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>

using namespace undertow;
using Json=nlohmann::json;
namespace {
int fail(std::string_view detail,std::size_t line=0,std::string_view request={}) {
    Json result={{"ok",false},{"protocol","undertow/1"},{"error",detail},{"line",line}};
    if(!request.empty()&&request.size()<=65536) {
        const auto object=Json::parse(request,nullptr,false);
        if(object.is_object()&&object.contains("id"))result["id"]=object["id"];
    }
    std::cout<<result.dump(-1,' ',false,Json::error_handler_t::replace)<<std::endl;
    return 2;
}
}
int main(int argc,char** argv) try {
    namespace fs=std::filesystem;
    fs::path map=fs::absolute(argv[0]).parent_path()/"data"/"station.utw",file;
    std::string query;
    bool freeze=false,island=false;
    for(int i=1;i<argc;i++){
        std::string arg=argv[i];
        if(arg=="--map" && i+1<argc) map=argv[++i];
        else if(arg=="--file" && i+1<argc)file=argv[++i];
        else if(arg=="--island")island=true;
        else if(arg=="--freeze")freeze=true;
        else if(arg=="--describe")query=R"({"op":"describe"})";
        else if(arg=="--level")query=R"({"op":"map"})";
        else if(arg=="--help" || arg=="-h"){
            std::cout<<"undertow_agent [--island] [--map file.utw] [--file run.jsonl | --describe | --level] [--freeze]\n"
                       "With --freeze, emit replay inputs and checks instead of responses.\n"
                       "Default: one request per line on stdin, one reply per line on stdout.\n"
                       "Start with {\"op\":\"describe\"}. Use --file to stop on the first error.\n";
            return 0;
        } else return fail("Invalid arguments. Use --help.");
    }
    World world=readWorld(map);
    if(island)expandIsland(world);
    Session session(world);
    if(!query.empty()){
        if(!file.empty()||freeze)return fail("Use a single input mode");
        std::cout<<session.execute(query)<<'\n';return 0;
    }
    std::ifstream replay;
    if(!file.empty()){
        replay.open(file);if(!replay)return fail("Cannot read replay file");
    }
    auto& in=file.empty()?std::cin:replay;
    std::string line;
    std::size_t number=0,commands=0;
    bool errors=false;
    while(std::getline(in,line)){
        ++number;
        if(line.find_first_not_of(" \t\r")==line.npos)continue;
        ++commands;
        try {
            if(freeze)session.execute(line,&std::cout);
            else std::cout<<session.execute(line)<<std::endl;
        }
        catch(const std::exception& e){
            fail(e.what(),number,line);errors=true;
            if(!file.empty()||freeze)return 2;
        }
    }
    if(!commands||in.bad())return fail("No readable commands");
    return errors?2:0;
} catch(const std::exception& e) { return fail(e.what()); }
