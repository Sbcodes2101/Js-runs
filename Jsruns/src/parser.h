#pragma once
#include "lexer.h"
#include "ast.h"
#include <stdexcept>
#include <string>
#include <vector>

class Parser {
    std::vector<Token> tokens;
    size_t pos = 0;

    Token& cur()  { return tokens[pos]; }
    Token& peek(int off=1){ size_t i=pos+off; return i<tokens.size()?tokens[i]:tokens.back(); }

    bool atEnd(){ return cur().type == TT::Eof; }

    Token consume(){
        Token t = cur();
        if(!atEnd()) pos++;
        return t;
    }

    Token expect(TT tt, const std::string& val=""){
        if(cur().type != tt || (!val.empty() && cur().val != val)){
            throw std::runtime_error("Expected '"+val+"' got '"+cur().val+"' at line "+std::to_string(cur().line));
        }
        return consume();
    }

    bool check(TT tt, const std::string& val=""){
        if(cur().type != tt) return false;
        return val.empty() || cur().val == val;
    }

    bool match(TT tt, const std::string& val=""){
        if(check(tt,val)){ consume(); return true; }
        return false;
    }

    void skipSemicolon(){
        if(check(TT::Punct,";")) consume();
    }

    // ── Statements ────────────────────────────────────────────────────────────

    NodePtr parseProgram(){
        auto n = makeNode(NodeType::Program);
        while(!atEnd()) n->children.push_back(parseStatement());
        return n;
    }

    NodePtr parseStatement(){
        int ln = cur().line;

        if(check(TT::Punct,"{")) return parseBlock();

        if(check(TT::Keyword,"let")||check(TT::Keyword,"const")||check(TT::Keyword,"var"))
            return parseVarDecl();

        if(check(TT::Keyword,"function")) return parseFuncDecl();

        if(check(TT::Keyword,"if"))       return parseIf();
        if(check(TT::Keyword,"while"))    return parseWhile();
        if(check(TT::Keyword,"do"))       return parseDoWhile();
        if(check(TT::Keyword,"for"))      return parseFor();
        if(check(TT::Keyword,"return"))   return parseReturn();
        if(check(TT::Keyword,"break"))    { consume(); skipSemicolon(); auto n=makeNode(NodeType::BreakStmt,ln); return n; }
        if(check(TT::Keyword,"continue")) { consume(); skipSemicolon(); auto n=makeNode(NodeType::ContinueStmt,ln); return n; }
        if(check(TT::Keyword,"switch"))   return parseSwitch();
        if(check(TT::Keyword,"throw"))    return parseThrow();
        if(check(TT::Keyword,"try"))      return parseTryCatch();

        // expression statement
        auto expr = parseExpression();
        skipSemicolon();
        auto n = makeNode(NodeType::ExprStmt, ln);
        n->children.push_back(expr);
        return n;
    }

    NodePtr parseBlock(){
        int ln = cur().line;
        expect(TT::Punct,"{");
        auto n = makeNode(NodeType::BlockStmt, ln);
        while(!check(TT::Punct,"}") && !atEnd())
            n->children.push_back(parseStatement());
        expect(TT::Punct,"}");
        return n;
    }

    NodePtr parseVarDecl(){
        int ln = cur().line;
        consume(); // let/const/var
        auto n = makeNode(NodeType::VarDecl, ln);
        // supports: let a, b = 2, c;
        do {
            std::string name = expect(TT::Ident).val;
            n->keys.push_back(name);
            if(check(TT::Op,"=")){
                consume();
                n->children.push_back(parseExpression());
            } else {
                n->children.push_back(nullptr); // no initializer
            }
        } while(match(TT::Punct,","));
        skipSemicolon();
        return n;
    }

    NodePtr parseFuncDecl(){
        int ln = cur().line;
        expect(TT::Keyword,"function");
        auto n = makeNode(NodeType::FuncDecl, ln);
        n->name = expect(TT::Ident).val;
        n->params = parseParamList();
        n->children.push_back(parseBlock());
        return n;
    }

    std::vector<std::string> parseParamList(){
        expect(TT::Punct,"(");
        std::vector<std::string> params;
        while(!check(TT::Punct,")") && !atEnd()){
            bool isRest = false;
            if(check(TT::Op,"...")) { consume(); isRest=true; }
            std::string p = expect(TT::Ident).val;
            if(isRest) p = "..." + p;
            params.push_back(p);
            // default param (skip the default value for simplicity)
            if(check(TT::Op,"=")){
                consume();
                parseAssignment(); // parse and discard default
            }
            if(!check(TT::Punct,")")) expect(TT::Punct,",");
        }
        expect(TT::Punct,")");
        return params;
    }

    NodePtr parseIf(){
        int ln = cur().line;
        expect(TT::Keyword,"if");
        expect(TT::Punct,"(");
        auto cond = parseExpression();
        expect(TT::Punct,")");
        auto then = parseStatement();
        auto n = makeNode(NodeType::IfStmt, ln);
        n->children.push_back(cond);
        n->children.push_back(then);
        if(check(TT::Keyword,"else")){
            consume();
            n->children.push_back(parseStatement());
        }
        return n;
    }

    NodePtr parseWhile(){
        int ln = cur().line;
        expect(TT::Keyword,"while");
        expect(TT::Punct,"(");
        auto cond = parseExpression();
        expect(TT::Punct,")");
        auto body = parseStatement();
        auto n = makeNode(NodeType::WhileStmt,ln);
        n->children.push_back(cond);
        n->children.push_back(body);
        return n;
    }

    NodePtr parseDoWhile(){
        int ln = cur().line;
        expect(TT::Keyword,"do");
        auto body = parseStatement();
        expect(TT::Keyword,"while");
        expect(TT::Punct,"(");
        auto cond = parseExpression();
        expect(TT::Punct,")");
        skipSemicolon();
        auto n = makeNode(NodeType::DoWhileStmt,ln);
        n->children.push_back(cond);
        n->children.push_back(body);
        return n;
    }

    NodePtr parseFor(){
        int ln = cur().line;
        expect(TT::Keyword,"for");
        expect(TT::Punct,"(");

        // Detect for..of / for..in
        // peek ahead: look for 'of' or 'in' after var decl
        // we'll parse the init part carefully
        size_t savedPos = pos;

        // try to detect for..of/in
        std::string declKind;
        if(check(TT::Keyword,"let")||check(TT::Keyword,"const")||check(TT::Keyword,"var")){
            declKind = cur().val;
            consume();
            if(check(TT::Ident)){
                std::string varName = cur().val;
                consume();
                if(check(TT::Keyword,"of")||check(TT::Keyword,"in")){
                    std::string kind = cur().val; consume();
                    auto iterable = parseExpression();
                    expect(TT::Punct,")");
                    auto body = parseStatement();
                    auto n = makeNode(kind=="of"?NodeType::ForOfStmt:NodeType::ForInStmt,ln);
                    n->name = varName;
                    n->children.push_back(iterable);
                    n->children.push_back(body);
                    return n;
                }
                // not for..of/in, backtrack
                pos = savedPos;
            } else {
                pos = savedPos;
            }
        }

        // normal for loop
        NodePtr init = nullptr;
        if(!check(TT::Punct,";")){
            if(check(TT::Keyword,"let")||check(TT::Keyword,"const")||check(TT::Keyword,"var")){
                init = parseVarDecl();
                // parseVarDecl already skips semicolon — but here we need to be careful
                // Actually parseVarDecl calls skipSemicolon, so we don't need another ;
            } else {
                init = parseExpression();
                expect(TT::Punct,";");
            }
        } else {
            expect(TT::Punct,";");
        }

        NodePtr cond = nullptr;
        if(!check(TT::Punct,";")) cond = parseExpression();
        expect(TT::Punct,";");

        NodePtr update = nullptr;
        if(!check(TT::Punct,")")) update = parseExpression();
        expect(TT::Punct,")");

        auto body = parseStatement();

        auto n = makeNode(NodeType::ForStmt, ln);
        n->children.push_back(init);
        n->children.push_back(cond);
        n->children.push_back(update);
        n->children.push_back(body);
        return n;
    }

    NodePtr parseReturn(){
        int ln = cur().line;
        expect(TT::Keyword,"return");
        auto n = makeNode(NodeType::ReturnStmt, ln);
        if(!check(TT::Punct,";") && !check(TT::Punct,"}") && !atEnd())
            n->children.push_back(parseExpression());
        skipSemicolon();
        return n;
    }

    NodePtr parseSwitch(){
        int ln = cur().line;
        expect(TT::Keyword,"switch");
        expect(TT::Punct,"(");
        auto disc = parseExpression();
        expect(TT::Punct,")");
        expect(TT::Punct,"{");
        auto n = makeNode(NodeType::SwitchStmt, ln);
        n->children.push_back(disc);
        // cases stored as pairs: test (nullptr for default), block
        while(!check(TT::Punct,"}") && !atEnd()){
            if(check(TT::Keyword,"case")){
                consume();
                n->children.push_back(parseExpression());
                expect(TT::Punct,":");
            } else {
                expect(TT::Keyword,"default");
                expect(TT::Punct,":");
                n->children.push_back(nullptr); // nullptr = default
            }
            auto block = makeNode(NodeType::BlockStmt, ln);
            while(!check(TT::Keyword,"case")&&!check(TT::Keyword,"default")&&
                  !check(TT::Punct,"}")&&!atEnd())
                block->children.push_back(parseStatement());
            n->children.push_back(block);
        }
        expect(TT::Punct,"}");
        return n;
    }

    NodePtr parseThrow(){
        int ln = cur().line;
        expect(TT::Keyword,"throw");
        auto n = makeNode(NodeType::ThrowStmt, ln);
        n->children.push_back(parseExpression());
        skipSemicolon();
        return n;
    }

    NodePtr parseTryCatch(){
        int ln = cur().line;
        expect(TT::Keyword,"try");
        auto n = makeNode(NodeType::TryCatchStmt, ln);
        n->children.push_back(parseBlock()); // try body
        if(check(TT::Keyword,"catch")){
            consume();
            if(check(TT::Punct,"(")){
                consume();
                n->name = expect(TT::Ident).val; // catch param
                expect(TT::Punct,")");
            }
            n->children.push_back(parseBlock()); // catch body
        } else {
            n->children.push_back(nullptr);
        }
        if(check(TT::Keyword,"finally")){
            consume();
            n->children.push_back(parseBlock()); // finally
        }
        return n;
    }

    // ── Expressions ───────────────────────────────────────────────────────────
    NodePtr parseExpression(){
        // comma expression (rare, but handle for loop update)
        auto left = parseAssignment();
        while(check(TT::Punct,",")){
            // Only consume comma if NOT inside a call/array context
            // This is tricky. Simple approach: just return here.
            break;
        }
        return left;
    }

    NodePtr parseAssignment(){
        auto left = parseTernary();
        if(cur().type == TT::Op){
            const std::string& op = cur().val;
            if(op=="="||op=="+="||op=="-="||op=="*="||op=="/="||op=="%="||op=="**="){
                consume();
                auto right = parseAssignment();
                auto n = makeNode(NodeType::AssignExpr, left->line);
                n->op = op;
                n->children.push_back(left);
                n->children.push_back(right);
                return n;
            }
        }
        return left;
    }

    NodePtr parseTernary(){
        auto cond = parseOr();
        if(check(TT::Op,"?")){
            consume();
            auto then = parseAssignment();
            expect(TT::Punct,":");
            auto els = parseAssignment();
            auto n = makeNode(NodeType::ConditionalExpr, cond->line);
            n->children = {cond, then, els};
            return n;
        }
        // nullish coalescing
        if(check(TT::Op,"??")){
            consume();
            auto right = parseOr();
            auto n = makeNode(NodeType::BinaryExpr, cond->line);
            n->op = "??";
            n->children = {cond, right};
            return n;
        }
        return cond;
    }

    NodePtr parseOr(){
        auto left = parseAnd();
        while(check(TT::Op,"||")){
            consume();
            auto right = parseAnd();
            auto n = makeNode(NodeType::BinaryExpr, left->line);
            n->op = "||";
            n->children = {left, right};
            left = n;
        }
        return left;
    }

    NodePtr parseAnd(){
        auto left = parseEquality();
        while(check(TT::Op,"&&")){
            consume();
            auto right = parseEquality();
            auto n = makeNode(NodeType::BinaryExpr, left->line);
            n->op = "&&";
            n->children = {left, right};
            left = n;
        }
        return left;
    }

    NodePtr parseEquality(){
        auto left = parseRelational();
        while(cur().type==TT::Op && (cur().val=="=="||cur().val=="==="||
              cur().val=="!="||cur().val=="!==")){
            std::string op = consume().val;
            auto right = parseRelational();
            auto n = makeNode(NodeType::BinaryExpr, left->line);
            n->op = op;
            n->children = {left, right};
            left = n;
        }
        return left;
    }

    NodePtr parseRelational(){
        auto left = parseAdditive();
        while(cur().type==TT::Op && (cur().val=="<"||cur().val==">"||
              cur().val=="<="||cur().val==">=")){
            std::string op = consume().val;
            auto right = parseAdditive();
            auto n = makeNode(NodeType::BinaryExpr, left->line);
            n->op = op;
            n->children = {left, right};
            left = n;
        }
        // instanceof / in
        while(check(TT::Keyword,"instanceof")||check(TT::Keyword,"in")){
            std::string op = consume().val;
            auto right = parseAdditive();
            auto n = makeNode(NodeType::BinaryExpr, left->line);
            n->op = op;
            n->children = {left, right};
            left = n;
        }
        return left;
    }

    NodePtr parseAdditive(){
        auto left = parseMultiplicative();
        while(cur().type==TT::Op && (cur().val=="+"||cur().val=="-")){
            std::string op = consume().val;
            auto right = parseMultiplicative();
            auto n = makeNode(NodeType::BinaryExpr, left->line);
            n->op = op;
            n->children = {left, right};
            left = n;
        }
        return left;
    }

    NodePtr parseMultiplicative(){
        auto left = parseExponent();
        while(cur().type==TT::Op && (cur().val=="*"||cur().val=="/"||cur().val=="%")){
            std::string op = consume().val;
            auto right = parseExponent();
            auto n = makeNode(NodeType::BinaryExpr, left->line);
            n->op = op;
            n->children = {left, right};
            left = n;
        }
        return left;
    }

    NodePtr parseExponent(){
        auto left = parseUnary();
        if(check(TT::Op,"**")){
            consume();
            auto right = parseExponent(); // right-associative
            auto n = makeNode(NodeType::BinaryExpr, left->line);
            n->op = "**";
            n->children = {left, right};
            return n;
        }
        return left;
    }

    NodePtr parseUnary(){
        int ln = cur().line;
        if(check(TT::Op,"!")){
            consume();
            auto n = makeNode(NodeType::UnaryExpr, ln);
            n->op = "!"; n->children.push_back(parseUnary());
            return n;
        }
        if(check(TT::Op,"-")){
            consume();
            auto n = makeNode(NodeType::UnaryExpr, ln);
            n->op = "-"; n->children.push_back(parseUnary());
            return n;
        }
        if(check(TT::Op,"+")){
            consume();
            auto n = makeNode(NodeType::UnaryExpr, ln);
            n->op = "+"; n->children.push_back(parseUnary());
            return n;
        }
        if(check(TT::Op,"++")){
            consume();
            auto n = makeNode(NodeType::UnaryExpr, ln);
            n->op = "++pre"; n->children.push_back(parseUnary());
            return n;
        }
        if(check(TT::Op,"--")){
            consume();
            auto n = makeNode(NodeType::UnaryExpr, ln);
            n->op = "--pre"; n->children.push_back(parseUnary());
            return n;
        }
        if(check(TT::Keyword,"typeof")){
            consume();
            auto n = makeNode(NodeType::UnaryExpr, ln);
            n->op = "typeof"; n->children.push_back(parseUnary());
            return n;
        }
        if(check(TT::Keyword,"void")){
            consume();
            auto n = makeNode(NodeType::UnaryExpr, ln);
            n->op = "void"; n->children.push_back(parseUnary());
            return n;
        }
        if(check(TT::Keyword,"delete")){
            consume();
            auto n = makeNode(NodeType::UnaryExpr, ln);
            n->op = "delete"; n->children.push_back(parseUnary());
            return n;
        }
        return parsePostfix();
    }

    NodePtr parsePostfix(){
        auto expr = parseCallMember();
        if(check(TT::Op,"++")){
            consume();
            auto n = makeNode(NodeType::UnaryExpr, expr->line);
            n->op = "++post"; n->children.push_back(expr);
            return n;
        }
        if(check(TT::Op,"--")){
            consume();
            auto n = makeNode(NodeType::UnaryExpr, expr->line);
            n->op = "--post"; n->children.push_back(expr);
            return n;
        }
        return expr;
    }

    NodePtr parseCallMember(){
        auto obj = parsePrimary();
        while(true){
            if(check(TT::Op,".")||check(TT::Op,"?.")){
                bool optional = cur().val == "?.";
                consume();
                std::string prop = cur().val; consume();
                auto n = makeNode(NodeType::MemberExpr, obj->line);
                n->computed = false;
                n->name = prop;
                n->children.push_back(obj);
                obj = n;
            } else if(check(TT::Punct,"[")){
                consume();
                auto prop = parseExpression();
                expect(TT::Punct,"]");
                auto n = makeNode(NodeType::MemberExpr, obj->line);
                n->computed = true;
                n->children.push_back(obj);
                n->children.push_back(prop);
                obj = n;
            } else if(check(TT::Punct,"(")){
                consume();
                std::vector<NodePtr> args;
                while(!check(TT::Punct,")") && !atEnd()){
                    if(check(TT::Op,"...")){
                        consume();
                        auto sp = makeNode(NodeType::SpreadExpr, cur().line);
                        sp->children.push_back(parseAssignment());
                        args.push_back(sp);
                    } else {
                        args.push_back(parseAssignment());
                    }
                    if(!check(TT::Punct,")")) expect(TT::Punct,",");
                }
                expect(TT::Punct,")");
                auto n = makeNode(NodeType::CallExpr, obj->line);
                n->children.push_back(obj);
                for(auto& a: args) n->children.push_back(a);
                obj = n;
            } else break;
        }
        return obj;
    }

    NodePtr parsePrimary(){
        int ln = cur().line;

        // number
        if(cur().type==TT::Number){
            auto n = makeNode(NodeType::NumberLit, ln);
            n->numVal = std::stod(consume().val);
            return n;
        }
        // string
        if(cur().type==TT::String){
            auto n = makeNode(NodeType::StringLit, ln);
            n->strVal = consume().val;
            return n;
        }
        // bool
        if(cur().type==TT::Bool){
            auto n = makeNode(NodeType::BoolLit, ln);
            n->boolVal = consume().val == "true";
            return n;
        }
        // null
        if(cur().type==TT::Null){ consume(); return makeNode(NodeType::NullLit, ln); }
        // undefined
        if(cur().type==TT::Undefined){ consume(); return makeNode(NodeType::UndefLit, ln); }

        // array literal
        if(check(TT::Punct,"[")){
            consume();
            auto n = makeNode(NodeType::ArrayLit, ln);
            while(!check(TT::Punct,"]") && !atEnd()){
                if(check(TT::Op,"...")){
                    consume();
                    auto sp = makeNode(NodeType::SpreadExpr, cur().line);
                    sp->children.push_back(parseAssignment());
                    n->children.push_back(sp);
                } else {
                    n->children.push_back(parseAssignment());
                }
                if(!check(TT::Punct,"]")) match(TT::Punct,",");
            }
            expect(TT::Punct,"]");
            return n;
        }

        // object literal
        if(check(TT::Punct,"{")){
            consume();
            auto n = makeNode(NodeType::ObjectLit, ln);
            while(!check(TT::Punct,"}") && !atEnd()){
                // spread in object
                if(check(TT::Op,"...")){
                    consume();
                    n->keys.push_back("...");
                    n->children.push_back(parseAssignment());
                } else {
                    std::string key;
                    if(cur().type==TT::String){ key=consume().val; }
                    else { key = consume().val; } // ident or keyword used as key
                    n->keys.push_back(key);
                    if(check(TT::Punct,":")){
                        consume();
                        n->children.push_back(parseAssignment());
                    } else if(check(TT::Punct,"(")){
                        // method shorthand: { foo(a,b){ } }
                        auto fn = makeNode(NodeType::FuncExpr, ln);
                        fn->params = parseParamList();
                        fn->children.push_back(parseBlock());
                        n->children.push_back(fn);
                    } else {
                        // shorthand { x } => { x: x }
                        auto id = makeNode(NodeType::Identifier, ln);
                        id->name = key;
                        n->children.push_back(id);
                    }
                }
                if(!check(TT::Punct,"}")) match(TT::Punct,",");
            }
            expect(TT::Punct,"}");
            return n;
        }

        // grouped expression / arrow function
        if(check(TT::Punct,"(")){
            // peek: is this an arrow function?
            // heuristic: if params list followed by ) =>
            size_t savedPos = pos;
            try {
                consume(); // (
                std::vector<std::string> params;
                while(!check(TT::Punct,")") && !atEnd()){
                    bool isRest = false;
                    if(check(TT::Op,"...")) { consume(); isRest=true; }
                    if(cur().type!=TT::Ident) throw std::runtime_error("not arrow");
                    std::string p = consume().val;
                    if(isRest) p = "..." + p;
                    params.push_back(p);
                    if(check(TT::Op,"=")){
                        consume();
                        parseAssignment(); // skip default
                    }
                    if(!check(TT::Punct,")")) expect(TT::Punct,",");
                }
                expect(TT::Punct,")");
                if(check(TT::Op,"=>")){
                    consume();
                    auto n = makeNode(NodeType::ArrowFunc, ln);
                    n->params = params;
                    if(check(TT::Punct,"{")){
                        n->children.push_back(parseBlock());
                    } else {
                        auto ret = makeNode(NodeType::ReturnStmt, ln);
                        ret->children.push_back(parseAssignment());
                        auto block = makeNode(NodeType::BlockStmt, ln);
                        block->children.push_back(ret);
                        n->children.push_back(block);
                    }
                    return n;
                }
                // not arrow, backtrack
                pos = savedPos;
            } catch(...){
                pos = savedPos;
            }
            // grouped
            expect(TT::Punct,"(");
            auto expr = parseExpression();
            expect(TT::Punct,")");
            return expr;
        }

        // function expression
        if(check(TT::Keyword,"function")){
            consume();
            auto n = makeNode(NodeType::FuncExpr, ln);
            if(cur().type==TT::Ident) n->name = consume().val; // named func expr
            n->params = parseParamList();
            n->children.push_back(parseBlock());
            return n;
        }

        // identifier (including single-param arrow: x => ...)
        if(cur().type==TT::Ident){
            std::string name = cur().val;
            consume();
            // check for arrow
            if(check(TT::Op,"=>")){
                consume();
                auto n = makeNode(NodeType::ArrowFunc, ln);
                n->params = {name};
                if(check(TT::Punct,"{")){
                    n->children.push_back(parseBlock());
                } else {
                    auto ret = makeNode(NodeType::ReturnStmt, ln);
                    ret->children.push_back(parseAssignment());
                    auto block = makeNode(NodeType::BlockStmt, ln);
                    block->children.push_back(ret);
                    n->children.push_back(block);
                }
                return n;
            }
            auto n = makeNode(NodeType::Identifier, ln);
            n->name = name;
            return n;
        }

        // new expression
        if(check(TT::Keyword,"new")){
            consume();
            auto n = makeNode(NodeType::NewExpr, ln);
            n->children.push_back(parseCallMember());
            return n;
        }

        throw std::runtime_error("Unexpected token '"+cur().val+"' at line "+std::to_string(cur().line));
    }

public:
    Parser(std::vector<Token> toks) : tokens(std::move(toks)) {}

    NodePtr parse(){
        return parseProgram();
    }
};
