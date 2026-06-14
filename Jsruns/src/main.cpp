#include "lexer.h"
#include "parser.h"
#include "interpreter.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <stdexcept>

std::string readFile(const std::string& path){
    std::ifstream f(path);
    if(!f) throw std::runtime_error("Cannot open file: " + path);
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

int main(int argc, char* argv[]){
    std::string source;

    if(argc >= 2){
        // read from file
        try { source = readFile(argv[1]); }
        catch(std::exception& e){ std::cerr << e.what() << "\n"; return 1; }
    } else {
        // read from stdin
        std::ostringstream ss;
        ss << std::cin.rdbuf();
        source = ss.str();
    }

    try {
        Lexer lexer(source);
        auto tokens = lexer.tokenize();

        Parser parser(tokens);
        auto ast = parser.parse();

        Interpreter interp;
        interp.run(ast);

    } catch(ReturnSignal&){
        // top-level return — ignore
    } catch(std::exception& e){
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
