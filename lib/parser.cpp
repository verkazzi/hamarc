
#include<cstring>

#include "parser.h"

void LongOptions(char* arg,OptionStruct& opt){
    if (strcmp(arg,"--create")==0){
        opt.is_create_=true;
    }else if(strcmp(arg,"--list")==0){
        opt.is_list_=true;
    }else if(strcmp(arg,"--extract")==0){
        opt.is_extract_=true;
    }
	else if(strcmp(arg,"--append")==0){
        opt.is_append_=true;
    }else if(strcmp(arg,"--delete")==0){
        opt.is_delete_=true;
    }
	else if(strcmp(arg,"--concatenate")==0){
        opt.is_concatenate_=true;
    }
}
void ShortOptions(char arg,OptionStruct& opt){
    if (arg=='c'){
        opt.is_create_=true;
    }else if(arg=='l'){
        opt.is_list_=true;
    }else if(arg=='x'){
        opt.is_extract_=true;
    }else if (arg=='a'){
        opt.is_append_=true;
    }else if(arg=='d'){
        opt.is_delete_=true;
    }else if(arg=='A'){
        opt.is_concatenate_=true;
    }
}
bool Options(int argc,char** argv,OptionStruct& opt){
    for (int i=1;i<argc;i++){
        if (strcmp(argv[i],"-f")==0 || strcmp(argv[i],"--file")==0){
            if(i+1<argc){
                opt.is_file_=true;
                opt.archive_name_=argv[i+1];
                ++i;
                continue;
            }else return false;
        }else if(strncmp(argv[i],"--file=",7)==0){
            opt.is_file_=true;
            opt.archive_name_=argv[i]+7;
            continue;
        }
        if (argv[i][0]=='-' && strlen(argv[i])==2){
            ShortOptions(argv[i][1],opt);
            continue;
        }
        if(argv[i][0]=='-' && argv[i][1]=='-') {
            LongOptions(argv[i],opt);
            continue;
        }
        opt.file_names_.push_back(argv[i]);

        }
        return true;
}
