#include "parser.h"
#include "core_logic.h"

#include <iostream>

int main(int argc,char** argv) {
    OptionStruct opt;
    if (!Options(argc,argv, opt)) {
        std::cerr<<"Invalid arguments\n";
        return 1;
    }
    bool result=false;
    if (opt.is_create_){
        result=CreateArchive(opt);
    }else if(opt.is_list_){
        result=ListArchive(opt);
    }else if(opt.is_extract_){
        result=ExtractArchive(opt);
    }else if(opt.is_append_){
        result=AppendToArchive(opt);
    }else if(opt.is_delete_){
        result=DeleteFromArchive(opt);
    }else if(opt.is_concatenate_){
        result=ConcatenateArchives(opt);
    }else{
        std::cerr<<"No operation specified\n";
        return 1;
    }
    if(!result){
        std::cerr<<"Operation failed\n";
        return 1;
    }
    return 0;
}
