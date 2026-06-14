#pragma once
#include <string>
#include <vector>
#include <stdexcept>
#include <cctype>
#include <unordered_set>

// ─── Token types ──────────────────────────────────────────────────────────────
enum class TT {
    Number, String, Bool, Null, Undefined,
    Ident, Keyword, Op, Punct, Eof
};

struct Token {
    TT          type;
    std::string val;
    int         line = 0;
};

// keywords
static const std::unordered_set<std::string> KEYWORDS = {
    "let","const","var","function","return","if","else","while","for","do",
    "break","continue","new","this","typeof","instanceof","in","of",
    "true","false","null","undefined","switch","case","default","class",
    "extends","super","import","export","throw","try","catch","finally",
    "delete","void","yield","async","await"
};

// ─── Lexer ────────────────────────────────────────────────────────────────────
class Lexer {
    std::string src;
    size_t pos = 0;
    int    line = 1;

    char cur()  { return pos < src.size() ? src[pos] : '\0'; }
    char peek(int offset=1){ return (pos+offset)<src.size()?src[pos+offset]:'\0'; }
    char advance(){ char c=cur(); if(c=='\n') line++; pos++; return c; }

    void skipWhitespaceAndComments(){
        while(pos < src.size()){
            // whitespace
            if(std::isspace(cur())){ advance(); continue; }
            // line comment
            if(cur()=='/' && peek()=='/'){
                while(pos<src.size() && cur()!='\n') advance();
                continue;
            }
            // block comment
            if(cur()=='/' && peek()=='*'){
                advance(); advance();
                while(pos<src.size()){
                    if(cur()=='*' && peek()=='/'){ advance(); advance(); break; }
                    advance();
                }
                continue;
            }
            break;
        }
    }

    Token readString(char quote){
        advance(); // skip opening quote
        std::string s;
        while(pos < src.size() && cur() != quote){
            if(cur()=='\\'){
                advance();
                char e = advance();
                switch(e){
                    case 'n': s+='\n'; break;
                    case 't': s+='\t'; break;
                    case 'r': s+='\r'; break;
                    case '\\': s+='\\'; break;
                    case '\'': s+='\''; break;
                    case '"':  s+='"';  break;
                    case '`':  s+='`';  break;
                    default:   s+=e;    break;
                }
            } else {
                s += advance();
            }
        }
        advance(); // skip closing quote
        return {TT::String, s, line};
    }

    Token readTemplateLiteral(){
        advance(); // skip `
        std::string s;
        while(pos < src.size() && cur() != '`'){
            if(cur()=='$' && peek()=='{'){
                // For simplicity, treat ${...} as raw text in basic implementation
                // A full implementation would evaluate the expression
                s += advance(); // $
                s += advance(); // {
                int depth=1;
                while(pos<src.size() && depth>0){
                    char c=cur();
                    if(c=='{') depth++;
                    else if(c=='}') depth--;
                    if(depth>0) s+=advance();
                    else advance();
                }
            } else if(cur()=='\\'){
                advance();
                char e=advance();
                switch(e){
                    case 'n': s+='\n'; break;
                    case 't': s+='\t'; break;
                    default:  s+=e;    break;
                }
            } else {
                s += advance();
            }
        }
        advance(); // skip closing `
        return {TT::String, s, line};
    }

    Token readNumber(){
        std::string s;
        while(pos<src.size() && (std::isdigit(cur())||cur()=='.'))
            s += advance();
        // exponent
        if(pos<src.size() && (cur()=='e'||cur()=='E')){
            s += advance();
            if(cur()=='+'||cur()=='-') s+=advance();
            while(pos<src.size()&&std::isdigit(cur())) s+=advance();
        }
        return {TT::Number, s, line};
    }

    Token readIdent(){
        std::string s;
        while(pos<src.size() && (std::isalnum(cur())||cur()=='_'||cur()=='$'))
            s += advance();
        if(s=="true"||s=="false") return {TT::Bool, s, line};
        if(s=="null")             return {TT::Null, s, line};
        if(s=="undefined")        return {TT::Undefined, s, line};
        if(KEYWORDS.count(s))     return {TT::Keyword, s, line};
        return {TT::Ident, s, line};
    }

public:
    Lexer(const std::string& source) : src(source) {}

    std::vector<Token> tokenize(){
        std::vector<Token> tokens;
        while(true){
            skipWhitespaceAndComments();
            if(pos >= src.size()){ tokens.push_back({TT::Eof,"",line}); break; }

            char c = cur();

            // strings
            if(c=='"'||c=='\'') { tokens.push_back(readString(c)); continue; }
            if(c=='`')          { tokens.push_back(readTemplateLiteral()); continue; }

            // numbers (including .5 style)
            if(std::isdigit(c)||(c=='.'&&std::isdigit(peek())))
                { tokens.push_back(readNumber()); continue; }

            // identifiers / keywords
            if(std::isalpha(c)||c=='_'||c=='$')
                { tokens.push_back(readIdent()); continue; }

            // multi-char operators
            // 3-char
            if(pos+2<src.size()){
                std::string three = src.substr(pos,3);
                if(three=="==="||three=="!=="||three=="**="||three==">>="||three=="<<="){
                    pos+=3; tokens.push_back({TT::Op,three,line}); continue;
                }
                if(three=="..."){
                    pos+=3; tokens.push_back({TT::Op,"...",line}); continue;
                }
            }
            // 2-char
            if(pos+1<src.size()){
                std::string two = src.substr(pos,2);
                if(two=="=="||two=="!="||two=="<="||two==">="||two=="&&"||two=="||"||
                   two=="++"||two=="--"||two=="+="||two=="-="||two=="*="||two=="/="||
                   two=="%="||two=="**"||two=="=>"||two=="??"||two=="?."||
                   two==">>"||two=="<<"||two=="!!")
                {
                    pos+=2; tokens.push_back({TT::Op,two,line}); continue;
                }
            }
            // single-char operator or punct
            std::string s(1,c); advance();
            TT tt = TT::Op;
            if(c=='('||c==')'||c=='{'||c=='}'||c=='['||c==']'||c==';'||c==','||c==':')
                tt = TT::Punct;
            tokens.push_back({tt,s,line});
        }
        return tokens;
    }
};
