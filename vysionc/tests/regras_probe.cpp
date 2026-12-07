#include <ast/ast.hpp>
#include <lexer/tokenizer.hpp>
#include <sema/sema.hpp>
#include <fstream>
#include <iostream>
#include <sstream>
std::string read(const char* p){std::ifstream f(p);std::stringstream s;s<<f.rdbuf();return s.str();}
int main(int argc,char**argv){
  for(int i=1;i<argc;i++){
    std::string src=read(argv[i]);
    vysionc::tokenizer lexer; vysionc::Tokens tokens=lexer(src);
    vysionc::Ast ast(tokens);
    std::vector<std::unique_ptr<vysionc::nodes::node>> program;
    while(auto n=ast.Transform_Node()) program.push_back(std::move(n));
    vysionc::Sema sema; sema.Set_Require_Entry_Point(true);
    size_t nodes=program.size();
    bool ok=sema.Analyze(program,"Main.vy");
    std::cout<<(ok&&nodes>0?"OK  ":"FAIL")<<" "<<argv[i]<<" nodes="<<nodes;
    if(!ok||nodes==0){ for(auto&d:sema.Get_Diagnostics().Filter(vysionc::Severity::Error)) std::cout<<"\n      "<<vysionc::To_String(d.kind)<<": "<<d.message; if(nodes==0) std::cout<<"\n      (parse failed: nenhum nó de topo)";}
    std::cout<<"\n";
  }
}
