#pragma once
#include "ast.h"
#include "env.h"
#include "value.h"
#include <iostream>
#include <sstream>
#include <cmath>
#include <algorithm>
#include <stdexcept>
#include <random>
#include <chrono>

// ── Control flow signals ──────────────────────────────────────────────────────
struct ReturnSignal  { Value val; };
struct BreakSignal   {};
struct ContinueSignal{};
struct ThrowSignal   { Value val; };

// ── JS Function closure ───────────────────────────────────────────────────────
struct JSClosure {
    std::vector<std::string> params;
    NodePtr                  body;
    EnvPtr                   closure;
};

// ── Interpreter ───────────────────────────────────────────────────────────────
class Interpreter {
    EnvPtr globalEnv;

    // ── helpers ──────────────────────────────────────────────────────────────

    bool strictEquals(const Value& a, const Value& b){
        if(a.type != b.type) return false;
        switch(a.type){
            case ValueType::Number:    return a.num == b.num;
            case ValueType::String:    return a.str == b.str;
            case ValueType::Bool:      return a.b   == b.b;
            case ValueType::Null:      return true;
            case ValueType::Undefined: return true;
            default: return false; // objects/arrays: same reference (simplified)
        }
    }

    bool looseEquals(const Value& a, const Value& b){
        // both same type → strict equals
        if(a.type == b.type) return strictEquals(a,b);
        // null == undefined
        if((a.isNull()||a.isUndef()) && (b.isNull()||b.isUndef())) return true;
        // number + string → convert string to number
        if(a.isNumber() && b.isString()) return a.num == b.toNumber();
        if(a.isString() && b.isNumber()) return a.toNumber() == b.num;
        // bool → convert to number
        if(a.isBool()) { Value na = Value::makeNum(a.toNumber()); return looseEquals(na,b); }
        if(b.isBool()) { Value nb = Value::makeNum(b.toNumber()); return looseEquals(a,nb); }
        return false;
    }

    std::string consoleStr(const Value& v){
        if(v.isArray()){
            std::string s = "[ ";
            for(size_t i=0;i<v.arr->size();i++){
                if(i) s += ", ";
                s += consoleStr((*v.arr)[i]);
            }
            s += " ]";
            return s;
        }
        if(v.isObject()){
            std::string s = "{ ";
            bool first=true;
            for(auto& [k,val]: *v.obj){
                if(!first) s+=", ";
                s += k + ": " + consoleStr(val);
                first=false;
            }
            s += " }";
            return s;
        }
        if(v.isString()) return v.str; // don't add quotes for console.log
        return v.toString();
    }

    // ── built-in setup ────────────────────────────────────────────────────────
    void setupGlobals(EnvPtr env){
        // console object
        auto consoleObj = std::make_shared<std::map<std::string,Value>>();
        (*consoleObj)["log"] = Value::makeFunc([this](std::vector<Value> args, EnvPtr){
            for(size_t i=0;i<args.size();i++){
                if(i) std::cout << " ";
                std::cout << consoleStr(args[i]);
            }
            std::cout << "\n";
            return Value::makeUndef();
        });
        Value console = Value(); console.type=ValueType::Object;
        console.obj = consoleObj;
        env->declare("console", console);

        // Math object
        auto mathObj = std::make_shared<std::map<std::string,Value>>();
        (*mathObj)["PI"]     = Value::makeNum(3.14159265358979323846);
        (*mathObj)["E"]      = Value::makeNum(2.71828182845904523536);
        (*mathObj)["floor"]  = Value::makeFunc([](std::vector<Value> a, EnvPtr){ return Value::makeNum(std::floor(a[0].toNumber())); });
        (*mathObj)["ceil"]   = Value::makeFunc([](std::vector<Value> a, EnvPtr){ return Value::makeNum(std::ceil(a[0].toNumber())); });
        (*mathObj)["round"]  = Value::makeFunc([](std::vector<Value> a, EnvPtr){ return Value::makeNum(std::round(a[0].toNumber())); });
        (*mathObj)["abs"]    = Value::makeFunc([](std::vector<Value> a, EnvPtr){ return Value::makeNum(std::abs(a[0].toNumber())); });
        (*mathObj)["sqrt"]   = Value::makeFunc([](std::vector<Value> a, EnvPtr){ return Value::makeNum(std::sqrt(a[0].toNumber())); });
        (*mathObj)["pow"]    = Value::makeFunc([](std::vector<Value> a, EnvPtr){ return Value::makeNum(std::pow(a[0].toNumber(),a[1].toNumber())); });
        (*mathObj)["max"]    = Value::makeFunc([](std::vector<Value> a, EnvPtr){
            double m = -std::numeric_limits<double>::infinity();
            for(auto& v: a) m = std::max(m, v.toNumber());
            return Value::makeNum(m);
        });
        (*mathObj)["min"]    = Value::makeFunc([](std::vector<Value> a, EnvPtr){
            double m = std::numeric_limits<double>::infinity();
            for(auto& v: a) m = std::min(m, v.toNumber());
            return Value::makeNum(m);
        });
        (*mathObj)["log"]    = Value::makeFunc([](std::vector<Value> a, EnvPtr){ return Value::makeNum(std::log(a[0].toNumber())); });
        (*mathObj)["log2"]   = Value::makeFunc([](std::vector<Value> a, EnvPtr){ return Value::makeNum(std::log2(a[0].toNumber())); });
        (*mathObj)["log10"]  = Value::makeFunc([](std::vector<Value> a, EnvPtr){ return Value::makeNum(std::log10(a[0].toNumber())); });
        (*mathObj)["sin"]    = Value::makeFunc([](std::vector<Value> a, EnvPtr){ return Value::makeNum(std::sin(a[0].toNumber())); });
        (*mathObj)["cos"]    = Value::makeFunc([](std::vector<Value> a, EnvPtr){ return Value::makeNum(std::cos(a[0].toNumber())); });
        (*mathObj)["tan"]    = Value::makeFunc([](std::vector<Value> a, EnvPtr){ return Value::makeNum(std::tan(a[0].toNumber())); });
        (*mathObj)["trunc"]  = Value::makeFunc([](std::vector<Value> a, EnvPtr){ return Value::makeNum(std::trunc(a[0].toNumber())); });
        (*mathObj)["sign"]   = Value::makeFunc([](std::vector<Value> a, EnvPtr){
            double v = a[0].toNumber();
            return Value::makeNum(v>0?1:v<0?-1:0);
        });
        (*mathObj)["random"] = Value::makeFunc([](std::vector<Value>, EnvPtr){
            static std::mt19937_64 rng(std::chrono::steady_clock::now().time_since_epoch().count());
            std::uniform_real_distribution<double> dist(0.0, 1.0);
            return Value::makeNum(dist(rng));
        });
        Value math; math.type=ValueType::Object; math.obj=mathObj;
        env->declare("Math", math);

        // Number
        env->declare("Number", Value::makeFunc([](std::vector<Value> a, EnvPtr){
            if(a.empty()) return Value::makeNum(0);
            return Value::makeNum(a[0].toNumber());
        }));

        // String constructor
        env->declare("String", Value::makeFunc([](std::vector<Value> a, EnvPtr){
            if(a.empty()) return Value::makeStr("");
            return Value::makeStr(a[0].toString());
        }));

        // Boolean
        env->declare("Boolean", Value::makeFunc([](std::vector<Value> a, EnvPtr){
            if(a.empty()) return Value::makeBool(false);
            return Value::makeBool(a[0].isTruthy());
        }));

        // parseInt / parseFloat
        env->declare("parseInt", Value::makeFunc([](std::vector<Value> a, EnvPtr){
            if(a.empty()) return Value::makeNum(std::nan(""));
            try {
                size_t idx;
                long long base = 10;
                if(a.size()>1) base = (long long)a[1].toNumber();
                long long v = std::stoll(a[0].toString(), &idx, (int)base);
                return Value::makeNum((double)v);
            } catch(...){ return Value::makeNum(std::nan("")); }
        }));
        env->declare("parseFloat", Value::makeFunc([](std::vector<Value> a, EnvPtr){
            if(a.empty()) return Value::makeNum(std::nan(""));
            try { return Value::makeNum(std::stod(a[0].toString())); }
            catch(...){ return Value::makeNum(std::nan("")); }
        }));
        env->declare("isNaN", Value::makeFunc([](std::vector<Value> a, EnvPtr){
            return Value::makeBool(std::isnan(a[0].toNumber()));
        }));
        env->declare("isFinite", Value::makeFunc([](std::vector<Value> a, EnvPtr){
            return Value::makeBool(std::isfinite(a[0].toNumber()));
        }));

        // Array
        auto arrayObj = std::make_shared<std::map<std::string,Value>>();
        (*arrayObj)["isArray"] = Value::makeFunc([](std::vector<Value> a, EnvPtr){
            return Value::makeBool(!a.empty() && a[0].isArray());
        });
        Value arrayVal; arrayVal.type=ValueType::Object; arrayVal.obj=arrayObj;
        env->declare("Array", arrayVal);

        // Object
        env->declare("Object", Value::makeFunc([this](std::vector<Value> a, EnvPtr env){
            if(a.empty()) return Value::makeObj({});
            // Object.keys etc are handled as member calls
            return a[0];
        }));
        // We'll also need Object.keys as a method — add after
        // Actually let's set Object as an object with methods
        auto objCons = std::make_shared<std::map<std::string,Value>>();
        (*objCons)["keys"]   = Value::makeFunc([](std::vector<Value> a, EnvPtr){
            if(!a[0].isObject()) return Value::makeArr({});
            std::vector<Value> keys;
            for(auto& [k,v]: *a[0].obj) keys.push_back(Value::makeStr(k));
            return Value::makeArr(keys);
        });
        (*objCons)["values"] = Value::makeFunc([](std::vector<Value> a, EnvPtr){
            if(!a[0].isObject()) return Value::makeArr({});
            std::vector<Value> vals;
            for(auto& [k,v]: *a[0].obj) vals.push_back(v);
            return Value::makeArr(vals);
        });
        (*objCons)["entries"] = Value::makeFunc([](std::vector<Value> a, EnvPtr){
            if(!a[0].isObject()) return Value::makeArr({});
            std::vector<Value> ents;
            for(auto& [k,v]: *a[0].obj)
                ents.push_back(Value::makeArr({Value::makeStr(k), v}));
            return Value::makeArr(ents);
        });
        (*objCons)["assign"] = Value::makeFunc([](std::vector<Value> a, EnvPtr){
            if(a.empty()||!a[0].isObject()) return Value::makeObj({});
            for(size_t i=1;i<a.size();i++){
                if(a[i].isObject()){
                    for(auto& [k,v]: *a[i].obj)
                        (*a[0].obj)[k] = v;
                }
            }
            return a[0];
        });
        Value objVal; objVal.type=ValueType::Object; objVal.obj=objCons;
        env->declare("Object", objVal);

        // JSON
        auto jsonObj = std::make_shared<std::map<std::string,Value>>();
        (*jsonObj)["stringify"] = Value::makeFunc([this](std::vector<Value> a, EnvPtr){
            if(a.empty()) return Value::makeUndef();
            return Value::makeStr(jsonStringify(a[0]));
        });
        Value json; json.type=ValueType::Object; json.obj=jsonObj;
        env->declare("JSON", json);
    }

    std::string jsonStringify(const Value& v){
        switch(v.type){
            case ValueType::Number: return v.toString();
            case ValueType::String: return "\""+v.str+"\"";
            case ValueType::Bool:   return v.b?"true":"false";
            case ValueType::Null:   return "null";
            case ValueType::Undefined: return "undefined";
            case ValueType::Array: {
                std::string s="[";
                for(size_t i=0;i<v.arr->size();i++){
                    if(i) s+=",";
                    s+=jsonStringify((*v.arr)[i]);
                }
                return s+"]";
            }
            case ValueType::Object: {
                std::string s="{";
                bool first=true;
                for(auto& [k,val]: *v.obj){
                    if(!first) s+=",";
                    s+="\""+k+"\":"+jsonStringify(val);
                    first=false;
                }
                return s+"}";
            }
            default: return "null";
        }
    }

    // ── call a JS closure ─────────────────────────────────────────────────────
    Value callClosure(JSClosure& cl, std::vector<Value> args, EnvPtr){
        auto callEnv = std::make_shared<Environment>(cl.closure);
        for(size_t i=0;i<cl.params.size();i++){
            std::string pname = cl.params[i];
            bool isRest = (pname.size()>3 && pname.substr(0,3)=="...");
            if(isRest){
                pname = pname.substr(3);
                std::vector<Value> rest(args.begin()+i, args.end());
                callEnv->declare(pname, Value::makeArr(rest));
            } else {
                callEnv->declare(pname, i<args.size()?args[i]:Value::makeUndef());
            }
        }
        try {
            execBlock(cl.body, callEnv);
        } catch(ReturnSignal& r){
            return r.val;
        }
        return Value::makeUndef();
    }

    // ── String methods ────────────────────────────────────────────────────────
    Value callStringMethod(Value strVal, const std::string& method, std::vector<Value> args){
        std::string& s = strVal.str;
        if(method=="length") return Value::makeNum(s.size()); // not a method call but just in case

        if(method=="toUpperCase"||method=="toLocaleUpperCase"){
            std::string r=s; for(char& c:r) c=std::toupper(c); return Value::makeStr(r);
        }
        if(method=="toLowerCase"||method=="toLocaleLowerCase"){
            std::string r=s; for(char& c:r) c=std::tolower(c); return Value::makeStr(r);
        }
        if(method=="trim"){
            size_t l=s.find_first_not_of(" \t\n\r");
            if(l==std::string::npos) return Value::makeStr("");
            size_t r=s.find_last_not_of(" \t\n\r");
            return Value::makeStr(s.substr(l,r-l+1));
        }
        if(method=="trimStart"||method=="trimLeft"){
            size_t l=s.find_first_not_of(" \t\n\r");
            return Value::makeStr(l==std::string::npos?std::string(""):s.substr(l));
        }
        if(method=="trimEnd"||method=="trimRight"){
            size_t r=s.find_last_not_of(" \t\n\r");
            return Value::makeStr(r==std::string::npos?std::string(""):s.substr(0,r+1));
        }
        if(method=="split"){
            std::string sep = args.empty()?"":args[0].toString();
            std::vector<Value> parts;
            if(sep.empty()){
                for(char c: s) parts.push_back(Value::makeStr(std::string(1,c)));
            } else {
                size_t p=0, f;
                while((f=s.find(sep,p))!=std::string::npos){
                    parts.push_back(Value::makeStr(s.substr(p,f-p)));
                    p=f+sep.size();
                }
                parts.push_back(Value::makeStr(s.substr(p)));
            }
            return Value::makeArr(parts);
        }
        if(method=="includes"){
            std::string needle = args.empty()?"":args[0].toString();
            return Value::makeBool(s.find(needle)!=std::string::npos);
        }
        if(method=="startsWith"){
            std::string prefix = args.empty()?"":args[0].toString();
            return Value::makeBool(s.substr(0,prefix.size())==prefix);
        }
        if(method=="endsWith"){
            std::string suffix = args.empty()?"":args[0].toString();
            if(suffix.size()>s.size()) return Value::makeBool(false);
            return Value::makeBool(s.substr(s.size()-suffix.size())==suffix);
        }
        if(method=="indexOf"){
            std::string needle = args.empty()?"":args[0].toString();
            auto pos = s.find(needle);
            return Value::makeNum(pos==std::string::npos?-1:(int)pos);
        }
        if(method=="lastIndexOf"){
            std::string needle = args.empty()?"":args[0].toString();
            auto pos = s.rfind(needle);
            return Value::makeNum(pos==std::string::npos?-1:(int)pos);
        }
        if(method=="slice"){
            int len=(int)s.size();
            int start=args.empty()?0:(int)args[0].toNumber();
            int end  =args.size()<2?len:(int)args[1].toNumber();
            if(start<0) start=std::max(0,len+start);
            if(end  <0) end  =std::max(0,len+end);
            start=std::min(start,len); end=std::min(end,len);
            if(start>=end) return Value::makeStr("");
            return Value::makeStr(s.substr(start,end-start));
        }
        if(method=="substring"){
            int len=(int)s.size();
            int start=args.empty()?0:(int)args[0].toNumber();
            int end  =args.size()<2?len:(int)args[1].toNumber();
            start=std::max(0,std::min(start,len));
            end  =std::max(0,std::min(end,len));
            if(start>end) std::swap(start,end);
            return Value::makeStr(s.substr(start,end-start));
        }
        if(method=="charAt"){
            int idx = args.empty()?0:(int)args[0].toNumber();
            if(idx<0||idx>=(int)s.size()) return Value::makeStr("");
            return Value::makeStr(std::string(1,s[idx]));
        }
        if(method=="charCodeAt"){
            int idx = args.empty()?0:(int)args[0].toNumber();
            if(idx<0||idx>=(int)s.size()) return Value::makeNum(std::nan(""));
            return Value::makeNum((unsigned char)s[idx]);
        }
        if(method=="replace"){
            if(args.size()<2) return strVal;
            std::string from=args[0].toString(), to=args[1].toString();
            size_t p=s.find(from);
            if(p==std::string::npos) return strVal;
            std::string r=s; r.replace(p,from.size(),to);
            return Value::makeStr(r);
        }
        if(method=="replaceAll"){
            if(args.size()<2) return strVal;
            std::string from=args[0].toString(), to=args[1].toString();
            std::string r=s;
            size_t p=0;
            while((p=r.find(from,p))!=std::string::npos){
                r.replace(p,from.size(),to); p+=to.size();
            }
            return Value::makeStr(r);
        }
        if(method=="padStart"){
            int len=args.empty()?0:(int)args[0].toNumber();
            std::string pad=args.size()<2?" ":args[1].toString();
            std::string r=s;
            while((int)r.size()<len) r=pad+r;
            return Value::makeStr(r.substr(r.size()-std::max((int)s.size(),len)));
        }
        if(method=="padEnd"){
            int len=args.empty()?0:(int)args[0].toNumber();
            std::string pad=args.size()<2?" ":args[1].toString();
            std::string r=s;
            while((int)r.size()<len) r+=pad;
            return Value::makeStr(r.substr(0,std::max((int)s.size(),len)));
        }
        if(method=="repeat"){
            int n=args.empty()?0:(int)args[0].toNumber();
            std::string r; for(int i=0;i<n;i++) r+=s;
            return Value::makeStr(r);
        }
        if(method=="concat"){
            std::string r=s;
            for(auto& a: args) r+=a.toString();
            return Value::makeStr(r);
        }
        if(method=="at"){
            int idx=args.empty()?0:(int)args[0].toNumber();
            if(idx<0) idx=(int)s.size()+idx;
            if(idx<0||idx>=(int)s.size()) return Value::makeUndef();
            return Value::makeStr(std::string(1,s[idx]));
        }
        throw std::runtime_error("String."+method+" not implemented");
    }

    // ── Array methods ─────────────────────────────────────────────────────────
    Value callArrayMethod(Value& arrVal, const std::string& method, std::vector<Value> args, EnvPtr env){
        auto& arr = *arrVal.arr;

        if(method=="push"){
            for(auto& a: args) arr.push_back(a);
            return Value::makeNum(arr.size());
        }
        if(method=="pop"){
            if(arr.empty()) return Value::makeUndef();
            Value v=arr.back(); arr.pop_back(); return v;
        }
        if(method=="shift"){
            if(arr.empty()) return Value::makeUndef();
            Value v=arr.front(); arr.erase(arr.begin()); return v;
        }
        if(method=="unshift"){
            for(int i=(int)args.size()-1;i>=0;i--)
                arr.insert(arr.begin(),args[i]);
            return Value::makeNum(arr.size());
        }
        if(method=="reverse"){
            std::reverse(arr.begin(),arr.end());
            return arrVal;
        }
        if(method=="join"){
            std::string sep=args.empty()?",":args[0].toString();
            std::string r;
            for(size_t i=0;i<arr.size();i++){
                if(i) r+=sep;
                r+=arr[i].toString();
            }
            return Value::makeStr(r);
        }
        if(method=="indexOf"){
            Value target=args.empty()?Value::makeUndef():args[0];
            for(size_t i=0;i<arr.size();i++)
                if(strictEquals(arr[i],target)) return Value::makeNum(i);
            return Value::makeNum(-1);
        }
        if(method=="lastIndexOf"){
            Value target=args.empty()?Value::makeUndef():args[0];
            for(int i=(int)arr.size()-1;i>=0;i--)
                if(strictEquals(arr[i],target)) return Value::makeNum(i);
            return Value::makeNum(-1);
        }
        if(method=="includes"){
            Value target=args.empty()?Value::makeUndef():args[0];
            for(auto& v: arr) if(strictEquals(v,target)) return Value::makeBool(true);
            return Value::makeBool(false);
        }
        if(method=="slice"){
            int len=(int)arr.size();
            int start=args.empty()?0:(int)args[0].toNumber();
            int end  =args.size()<2?len:(int)args[1].toNumber();
            if(start<0) start=std::max(0,len+start);
            if(end  <0) end  =std::max(0,len+end);
            start=std::min(start,len); end=std::min(end,len);
            std::vector<Value> r(arr.begin()+start, arr.begin()+end);
            return Value::makeArr(r);
        }
        if(method=="splice"){
            int len=(int)arr.size();
            int start=args.empty()?0:(int)args[0].toNumber();
            if(start<0) start=std::max(0,len+start);
            start=std::min(start,len);
            int delCount=args.size()<2?len-start:(int)args[1].toNumber();
            delCount=std::max(0,std::min(delCount,len-start));
            std::vector<Value> removed(arr.begin()+start, arr.begin()+start+delCount);
            arr.erase(arr.begin()+start, arr.begin()+start+delCount);
            for(int i=(int)args.size()-1;i>=2;i--)
                arr.insert(arr.begin()+start, args[i]);
            return Value::makeArr(removed);
        }
        if(method=="concat"){
            std::vector<Value> r=arr;
            for(auto& a: args){
                if(a.isArray()) for(auto& v: *a.arr) r.push_back(v);
                else r.push_back(a);
            }
            return Value::makeArr(r);
        }
        if(method=="flat"){
            int depth=args.empty()?1:(int)args[0].toNumber();
            std::function<std::vector<Value>(const std::vector<Value>&,int)> flatten =
                [&](const std::vector<Value>& a, int d) -> std::vector<Value> {
                std::vector<Value> r;
                for(auto& v: a){
                    if(v.isArray() && d>0){
                        auto inner=flatten(*v.arr,d-1);
                        for(auto& x: inner) r.push_back(x);
                    } else r.push_back(v);
                }
                return r;
            };
            return Value::makeArr(flatten(arr,depth));
        }
        if(method=="forEach"){
            if(args.empty()||!args[0].isFunction()) return Value::makeUndef();
            auto& fn = *args[0].fn;
            for(size_t i=0;i<arr.size();i++)
                fn({arr[i], Value::makeNum(i), arrVal}, env);
            return Value::makeUndef();
        }
        if(method=="map"){
            if(args.empty()||!args[0].isFunction()) return Value::makeArr({});
            auto& fn = *args[0].fn;
            std::vector<Value> r;
            for(size_t i=0;i<arr.size();i++)
                r.push_back(fn({arr[i], Value::makeNum(i), arrVal}, env));
            return Value::makeArr(r);
        }
        if(method=="filter"){
            if(args.empty()||!args[0].isFunction()) return Value::makeArr({});
            auto& fn = *args[0].fn;
            std::vector<Value> r;
            for(size_t i=0;i<arr.size();i++)
                if(fn({arr[i], Value::makeNum(i), arrVal}, env).isTruthy())
                    r.push_back(arr[i]);
            return Value::makeArr(r);
        }
        if(method=="reduce"){
            if(args.empty()||!args[0].isFunction()) throw std::runtime_error("reduce needs function");
            auto& fn = *args[0].fn;
            Value acc;
            size_t start=0;
            if(args.size()>1){ acc=args[1]; }
            else { if(arr.empty()) throw std::runtime_error("reduce of empty array"); acc=arr[0]; start=1; }
            for(size_t i=start;i<arr.size();i++)
                acc=fn({acc, arr[i], Value::makeNum(i), arrVal}, env);
            return acc;
        }
        if(method=="reduceRight"){
            if(args.empty()||!args[0].isFunction()) throw std::runtime_error("reduceRight needs function");
            auto& fn = *args[0].fn;
            Value acc;
            int start=(int)arr.size()-1;
            if(args.size()>1){ acc=args[1]; }
            else { if(arr.empty()) throw std::runtime_error("reduceRight of empty array"); acc=arr.back(); start=(int)arr.size()-2; }
            for(int i=start;i>=0;i--)
                acc=fn({acc, arr[i], Value::makeNum(i), arrVal}, env);
            return acc;
        }
        if(method=="find"){
            if(args.empty()||!args[0].isFunction()) return Value::makeUndef();
            auto& fn = *args[0].fn;
            for(size_t i=0;i<arr.size();i++)
                if(fn({arr[i], Value::makeNum(i), arrVal}, env).isTruthy()) return arr[i];
            return Value::makeUndef();
        }
        if(method=="findIndex"){
            if(args.empty()||!args[0].isFunction()) return Value::makeNum(-1);
            auto& fn = *args[0].fn;
            for(size_t i=0;i<arr.size();i++)
                if(fn({arr[i], Value::makeNum(i), arrVal}, env).isTruthy()) return Value::makeNum(i);
            return Value::makeNum(-1);
        }
        if(method=="some"){
            if(args.empty()||!args[0].isFunction()) return Value::makeBool(false);
            auto& fn = *args[0].fn;
            for(size_t i=0;i<arr.size();i++)
                if(fn({arr[i], Value::makeNum(i), arrVal}, env).isTruthy()) return Value::makeBool(true);
            return Value::makeBool(false);
        }
        if(method=="every"){
            if(args.empty()||!args[0].isFunction()) return Value::makeBool(true);
            auto& fn = *args[0].fn;
            for(size_t i=0;i<arr.size();i++)
                if(!fn({arr[i], Value::makeNum(i), arrVal}, env).isTruthy()) return Value::makeBool(false);
            return Value::makeBool(true);
        }
        if(method=="sort"){
            if(args.empty()||!args[0].isFunction()){
                std::sort(arr.begin(),arr.end(),[](const Value& a, const Value& b){
                    return a.toString() < b.toString();
                });
            } else {
                auto& fn = *args[0].fn;
                std::sort(arr.begin(),arr.end(),[&](const Value& a, const Value& b){
                    return fn({a,b},env).toNumber() < 0;
                });
            }
            return arrVal;
        }
        if(method=="fill"){
            Value fillVal = args.empty()?Value::makeUndef():args[0];
            int len=(int)arr.size();
            int start=args.size()<2?0:(int)args[1].toNumber();
            int end  =args.size()<3?len:(int)args[2].toNumber();
            if(start<0) start=std::max(0,len+start);
            if(end  <0) end  =std::max(0,len+end);
            for(int i=start;i<end&&i<len;i++) arr[i]=fillVal;
            return arrVal;
        }
        if(method=="keys"){
            std::vector<Value> keys;
            for(size_t i=0;i<arr.size();i++) keys.push_back(Value::makeNum(i));
            return Value::makeArr(keys);
        }
        if(method=="values"){
            return Value::makeArr(arr);
        }
        if(method=="entries"){
            std::vector<Value> ents;
            for(size_t i=0;i<arr.size();i++)
                ents.push_back(Value::makeArr({Value::makeNum(i), arr[i]}));
            return Value::makeArr(ents);
        }
        if(method=="flatMap"){
            if(args.empty()||!args[0].isFunction()) return Value::makeArr({});
            auto& fn = *args[0].fn;
            std::vector<Value> r;
            for(size_t i=0;i<arr.size();i++){
                Value mapped = fn({arr[i], Value::makeNum(i), arrVal}, env);
                if(mapped.isArray()) for(auto& v: *mapped.arr) r.push_back(v);
                else r.push_back(mapped);
            }
            return Value::makeArr(r);
        }
        if(method=="toString") return Value::makeStr([&](){
            std::string s;
            for(size_t i=0;i<arr.size();i++){if(i)s+=",";s+=arr[i].toString();}
            return s;
        }());
        throw std::runtime_error("Array."+method+" not implemented");
    }

    // ── eval ─────────────────────────────────────────────────────────────────
    Value eval(NodePtr node, EnvPtr env){
        if(!node) return Value::makeUndef();
        switch(node->type){
            // ── Literals
            case NodeType::NumberLit:  return Value::makeNum(node->numVal);
            case NodeType::StringLit:  return Value::makeStr(node->strVal);
            case NodeType::BoolLit:    return Value::makeBool(node->boolVal);
            case NodeType::NullLit:    return Value::makeNull();
            case NodeType::UndefLit:   return Value::makeUndef();

            case NodeType::ArrayLit: {
                std::vector<Value> elements;
                for(auto& child: node->children){
                    if(child && child->type==NodeType::SpreadExpr){
                        Value sp = eval(child->children[0], env);
                        if(sp.isArray()) for(auto& v: *sp.arr) elements.push_back(v);
                        else elements.push_back(sp);
                    } else {
                        elements.push_back(eval(child,env));
                    }
                }
                return Value::makeArr(elements);
            }

            case NodeType::ObjectLit: {
                std::map<std::string,Value> obj;
                for(size_t i=0;i<node->keys.size();i++){
                    if(node->keys[i]=="..."){
                        Value sp = eval(node->children[i],env);
                        if(sp.isObject()) for(auto& [k,v]: *sp.obj) obj[k]=v;
                    } else {
                        obj[node->keys[i]] = eval(node->children[i],env);
                    }
                }
                return Value::makeObj(obj);
            }

            // ── Identifier
            case NodeType::Identifier:
                return env->get(node->name);

            // ── Binary
            case NodeType::BinaryExpr:
                return evalBinary(node, env);

            // ── Unary
            case NodeType::UnaryExpr:
                return evalUnary(node, env);

            // ── Assignment
            case NodeType::AssignExpr:
                return evalAssign(node, env);

            // ── Ternary
            case NodeType::ConditionalExpr: {
                Value cond = eval(node->children[0],env);
                return cond.isTruthy()?eval(node->children[1],env):eval(node->children[2],env);
            }

            // ── Member access
            case NodeType::MemberExpr:
                return evalMember(node, env);

            // ── Call
            case NodeType::CallExpr:
                return evalCall(node, env);

            // ── new
            case NodeType::NewExpr:
                return evalNew(node, env);

            // ── Function expressions / arrow
            case NodeType::FuncExpr:
            case NodeType::ArrowFunc: {
                auto cl = std::make_shared<JSClosure>();
                cl->params  = node->params;
                cl->body    = node->children[0];
                cl->closure = env;
                std::string name = node->name;
                Value fn = Value::makeFunc([this, cl, name](std::vector<Value> args, EnvPtr callEnv) -> Value {
                    return callClosure(*cl, args, callEnv);
                });
                if(!name.empty()) env->declare(name, fn); // named func expr
                return fn;
            }

            // ── Statements
            case NodeType::ExprStmt:
                return eval(node->children[0], env);

            case NodeType::Program:
            case NodeType::BlockStmt:
                return execBlock(node, env);

            case NodeType::VarDecl:
                return execVarDecl(node, env);

            case NodeType::FuncDecl: {
                auto cl = std::make_shared<JSClosure>();
                cl->params  = node->params;
                cl->body    = node->children[0];
                cl->closure = env;
                std::string name = node->name;
                Value fn = Value::makeFunc([this, cl](std::vector<Value> args, EnvPtr callEnv) -> Value {
                    return callClosure(*cl, args, callEnv);
                });
                env->declare(name, fn);
                return Value::makeUndef();
            }

            case NodeType::IfStmt: {
                Value cond = eval(node->children[0], env);
                if(cond.isTruthy()){
                    auto ifEnv = std::make_shared<Environment>(env);
                    return eval(node->children[1], ifEnv);
                } else if(node->children.size()>2 && node->children[2]){
                    auto elseEnv = std::make_shared<Environment>(env);
                    return eval(node->children[2], elseEnv);
                }
                return Value::makeUndef();
            }

            case NodeType::WhileStmt: {
                auto loopEnv = std::make_shared<Environment>(env);
                while(eval(node->children[0],env).isTruthy()){
                    try { eval(node->children[1], loopEnv); }
                    catch(BreakSignal&)    { break; }
                    catch(ContinueSignal&) { continue; }
                }
                return Value::makeUndef();
            }

            case NodeType::DoWhileStmt: {
                auto loopEnv = std::make_shared<Environment>(env);
                do {
                    try { eval(node->children[1], loopEnv); }
                    catch(BreakSignal&)    { break; }
                    catch(ContinueSignal&) { continue; }
                } while(eval(node->children[0],env).isTruthy());
                return Value::makeUndef();
            }

            case NodeType::ForStmt: {
                auto forEnv = std::make_shared<Environment>(env);
                if(node->children[0]) eval(node->children[0], forEnv);
                while(true){
                    if(node->children[1]){
                        if(!eval(node->children[1], forEnv).isTruthy()) break;
                    }
                    try { eval(node->children[3], forEnv); }
                    catch(BreakSignal&)    { break; }
                    catch(ContinueSignal&) { }
                    if(node->children[2]) eval(node->children[2], forEnv);
                }
                return Value::makeUndef();
            }

            case NodeType::ForOfStmt: {
                Value iterable = eval(node->children[0], env);
                std::vector<Value> items;
                if(iterable.isArray()) items = *iterable.arr;
                else if(iterable.isString()){
                    for(char c: iterable.str) items.push_back(Value::makeStr(std::string(1,c)));
                }
                for(auto& item: items){
                    auto loopEnv = std::make_shared<Environment>(env);
                    loopEnv->declare(node->name, item);
                    try { eval(node->children[1], loopEnv); }
                    catch(BreakSignal&)    { break; }
                    catch(ContinueSignal&) { continue; }
                }
                return Value::makeUndef();
            }

            case NodeType::ForInStmt: {
                Value obj = eval(node->children[0], env);
                std::vector<std::string> keys;
                if(obj.isObject()) for(auto& [k,v]: *obj.obj) keys.push_back(k);
                else if(obj.isArray()) for(size_t i=0;i<obj.arr->size();i++) keys.push_back(std::to_string(i));
                for(auto& k: keys){
                    auto loopEnv = std::make_shared<Environment>(env);
                    loopEnv->declare(node->name, Value::makeStr(k));
                    try { eval(node->children[1], loopEnv); }
                    catch(BreakSignal&)    { break; }
                    catch(ContinueSignal&) { continue; }
                }
                return Value::makeUndef();
            }

            case NodeType::ReturnStmt: {
                Value v = node->children.empty()?Value::makeUndef():eval(node->children[0],env);
                throw ReturnSignal{v};
            }
            case NodeType::BreakStmt:    throw BreakSignal{};
            case NodeType::ContinueStmt: throw ContinueSignal{};

            case NodeType::SwitchStmt: {
                Value disc = eval(node->children[0], env);
                bool matched=false;
                auto swEnv = std::make_shared<Environment>(env);
                // children[1..] alternate: case-value, block, case-value, block ...
                for(size_t i=1;i<node->children.size();i+=2){
                    NodePtr caseVal = node->children[i];
                    NodePtr caseBlock = node->children[i+1];
                    if(!matched){
                        if(!caseVal){ matched=true; } // default
                        else {
                            Value cv = eval(caseVal, env);
                            if(strictEquals(disc,cv)) matched=true;
                        }
                    }
                    if(matched){
                        try { eval(caseBlock, swEnv); }
                        catch(BreakSignal&) { return Value::makeUndef(); }
                    }
                }
                return Value::makeUndef();
            }

            case NodeType::ThrowStmt: {
                Value v = eval(node->children[0], env);
                throw ThrowSignal{v};
            }

            case NodeType::TryCatchStmt: {
                try {
                    auto tryEnv = std::make_shared<Environment>(env);
                    eval(node->children[0], tryEnv);
                } catch(ThrowSignal& ts){
                    if(node->children.size()>1 && node->children[1]){
                        auto catchEnv = std::make_shared<Environment>(env);
                        if(!node->name.empty()) catchEnv->declare(node->name, ts.val);
                        eval(node->children[1], catchEnv);
                    }
                } catch(std::runtime_error& e){
                    if(node->children.size()>1 && node->children[1]){
                        auto catchEnv = std::make_shared<Environment>(env);
                        if(!node->name.empty()) catchEnv->declare(node->name, Value::makeStr(e.what()));
                        eval(node->children[1], catchEnv);
                    }
                }
                // finally
                if(node->children.size()>2 && node->children[2])
                    eval(node->children[2], env);
                return Value::makeUndef();
            }

            case NodeType::SpreadExpr:
                return eval(node->children[0], env);

            default:
                throw std::runtime_error("Unknown node type");
        }
    }

    Value execBlock(NodePtr node, EnvPtr env){
        Value last = Value::makeUndef();
        bool newScope = (node->type != NodeType::Program);
        EnvPtr blockEnv = newScope ? std::make_shared<Environment>(env) : env;
        // First pass: hoist function declarations
        for(auto& stmt: node->children){
            if(stmt && stmt->type==NodeType::FuncDecl){
                auto cl = std::make_shared<JSClosure>();
                cl->params = stmt->params;
                cl->body   = stmt->children[0];
                cl->closure = blockEnv;
                std::string name = stmt->name;
                Value fn = Value::makeFunc([this,cl](std::vector<Value> args, EnvPtr ce)->Value{
                    return callClosure(*cl,args,ce);
                });
                blockEnv->declare(name,fn);
            }
        }
        for(auto& stmt: node->children){
            last = eval(stmt, blockEnv);
        }
        return last;
    }

    Value execVarDecl(NodePtr node, EnvPtr env){
        for(size_t i=0;i<node->keys.size();i++){
            Value val = (i<node->children.size() && node->children[i])
                ? eval(node->children[i], env)
                : Value::makeUndef();
            env->declare(node->keys[i], val);
        }
        return Value::makeUndef();
    }

    Value evalBinary(NodePtr node, EnvPtr env){
        const std::string& op = node->op;
        // Short-circuit
        if(op=="&&"){
            Value l=eval(node->children[0],env);
            return l.isTruthy()?eval(node->children[1],env):l;
        }
        if(op=="||"){
            Value l=eval(node->children[0],env);
            return l.isTruthy()?l:eval(node->children[1],env);
        }
        if(op=="??"){
            Value l=eval(node->children[0],env);
            return (l.isNull()||l.isUndef())?eval(node->children[1],env):l;
        }

        Value l=eval(node->children[0],env);
        Value r=eval(node->children[1],env);

        if(op=="+"){
            // string concat if either is string
            if(l.isString()||r.isString())
                return Value::makeStr(l.toString()+r.toString());
            return Value::makeNum(l.toNumber()+r.toNumber());
        }
        if(op=="-") return Value::makeNum(l.toNumber()-r.toNumber());
        if(op=="*") return Value::makeNum(l.toNumber()*r.toNumber());
        if(op=="/") return Value::makeNum(l.toNumber()/r.toNumber());
        if(op=="%") return Value::makeNum(std::fmod(l.toNumber(),r.toNumber()));
        if(op=="**")return Value::makeNum(std::pow(l.toNumber(),r.toNumber()));

        if(op=="===") return Value::makeBool(strictEquals(l,r));
        if(op=="!==") return Value::makeBool(!strictEquals(l,r));
        if(op=="==")  return Value::makeBool(looseEquals(l,r));
        if(op=="!=")  return Value::makeBool(!looseEquals(l,r));

        if(op=="<")  return Value::makeBool(l.isString()&&r.isString()?l.str<r.str:l.toNumber()<r.toNumber());
        if(op==">")  return Value::makeBool(l.isString()&&r.isString()?l.str>r.str:l.toNumber()>r.toNumber());
        if(op=="<=") return Value::makeBool(l.isString()&&r.isString()?l.str<=r.str:l.toNumber()<=r.toNumber());
        if(op==">=") return Value::makeBool(l.isString()&&r.isString()?l.str>=r.str:l.toNumber()>=r.toNumber());

        if(op=="in"){
            if(r.isObject()) return Value::makeBool(r.obj->count(l.toString())>0);
            if(r.isArray())  { int i=(int)l.toNumber(); return Value::makeBool(i>=0&&i<(int)r.arr->size()); }
            return Value::makeBool(false);
        }

        throw std::runtime_error("Unknown binary op: "+op);
    }

    Value evalUnary(NodePtr node, EnvPtr env){
        const std::string& op = node->op;

        if(op=="typeof"){
            try {
                Value v = eval(node->children[0],env);
                switch(v.type){
                    case ValueType::Number:    return Value::makeStr("number");
                    case ValueType::String:    return Value::makeStr("string");
                    case ValueType::Bool:      return Value::makeStr("boolean");
                    case ValueType::Null:      return Value::makeStr("object");
                    case ValueType::Undefined: return Value::makeStr("undefined");
                    case ValueType::Function:  return Value::makeStr("function");
                    default:                   return Value::makeStr("object");
                }
            } catch(...){ return Value::makeStr("undefined"); }
        }
        if(op=="void"){ eval(node->children[0],env); return Value::makeUndef(); }
        if(op=="delete"){
            // simplified: delete obj.prop
            if(node->children[0]->type==NodeType::MemberExpr){
                auto& m = node->children[0];
                Value obj = eval(m->children[0],env);
                std::string key = m->computed?eval(m->children[1],env).toString():m->name;
                if(obj.isObject()) obj.obj->erase(key);
            }
            return Value::makeBool(true);
        }

        if(op=="++pre"){
            Value v = eval(node->children[0],env);
            Value newV = Value::makeNum(v.toNumber()+1);
            setLValue(node->children[0], newV, env);
            return newV;
        }
        if(op=="--pre"){
            Value v = eval(node->children[0],env);
            Value newV = Value::makeNum(v.toNumber()-1);
            setLValue(node->children[0], newV, env);
            return newV;
        }
        if(op=="++post"){
            Value v = eval(node->children[0],env);
            setLValue(node->children[0], Value::makeNum(v.toNumber()+1), env);
            return v;
        }
        if(op=="--post"){
            Value v = eval(node->children[0],env);
            setLValue(node->children[0], Value::makeNum(v.toNumber()-1), env);
            return v;
        }

        Value v = eval(node->children[0],env);
        if(op=="!")  return Value::makeBool(!v.isTruthy());
        if(op=="-")  return Value::makeNum(-v.toNumber());
        if(op=="+")  return Value::makeNum(v.toNumber());
        throw std::runtime_error("Unknown unary op: "+op);
    }

    // set a value to an lvalue (identifier or member expr)
    void setLValue(NodePtr node, Value val, EnvPtr env){
        if(node->type==NodeType::Identifier){
            env->set(node->name, val);
        } else if(node->type==NodeType::MemberExpr){
            Value obj = eval(node->children[0], env);
            std::string key = node->computed
                ? eval(node->children[1],env).toString()
                : node->name;
            if(obj.isArray()){
                try {
                    int idx = std::stoi(key);
                    if(idx>=0){
                        while((int)obj.arr->size()<=idx) obj.arr->push_back(Value::makeUndef());
                        (*obj.arr)[idx] = val;
                        return;
                    }
                } catch(...){}
            }
            if(obj.isObject()) (*obj.obj)[key] = val;
        }
    }

    Value evalAssign(NodePtr node, EnvPtr env){
        Value rhs = eval(node->children[1], env);
        const std::string& op = node->op;

        if(op!="="){
            Value lhs = eval(node->children[0], env);
            if(op=="+=") rhs = (lhs.isString()||rhs.isString())?Value::makeStr(lhs.toString()+rhs.toString()):Value::makeNum(lhs.toNumber()+rhs.toNumber());
            else if(op=="-=") rhs = Value::makeNum(lhs.toNumber()-rhs.toNumber());
            else if(op=="*=") rhs = Value::makeNum(lhs.toNumber()*rhs.toNumber());
            else if(op=="/=") rhs = Value::makeNum(lhs.toNumber()/rhs.toNumber());
            else if(op=="%=") rhs = Value::makeNum(std::fmod(lhs.toNumber(),rhs.toNumber()));
            else if(op=="**=")rhs = Value::makeNum(std::pow(lhs.toNumber(),rhs.toNumber()));
        }
        setLValue(node->children[0], rhs, env);
        return rhs;
    }

    Value evalMember(NodePtr node, EnvPtr env){
        Value obj = eval(node->children[0], env);
        std::string key = node->computed
            ? eval(node->children[1],env).toString()
            : node->name;

        // length property
        if(key=="length"){
            if(obj.isArray())  return Value::makeNum(obj.arr->size());
            if(obj.isString()) return Value::makeNum(obj.str.size());
            return Value::makeNum(0);
        }

        // string index access
        if(obj.isString()){
            try {
                int idx=std::stoi(key);
                if(idx>=0&&idx<(int)obj.str.size()) return Value::makeStr(std::string(1,obj.str[idx]));
            } catch(...){}
            // return a bound method placeholder
            return Value::makeFunc([this, obj, key](std::vector<Value> args, EnvPtr e) mutable -> Value {
                return callStringMethod(obj, key, args);
            });
        }

        // array methods
        if(obj.isArray()){
            try {
                int idx=std::stoi(key);
                if(idx>=0&&idx<(int)obj.arr->size()) return (*obj.arr)[idx];
                return Value::makeUndef();
            } catch(...){}
            return Value::makeFunc([this, obj, key](std::vector<Value> args, EnvPtr e) mutable -> Value {
                return callArrayMethod(obj, key, args, e);
            });
        }

        // object property
        if(obj.isObject()){
            auto it = obj.obj->find(key);
            if(it!=obj.obj->end()) return it->second;
            return Value::makeUndef();
        }

        // number methods (basic)
        if(obj.isNumber()){
            if(key=="toFixed"){
                return Value::makeFunc([obj](std::vector<Value> args, EnvPtr) -> Value {
                    int digits = args.empty()?0:(int)args[0].toNumber();
                    std::ostringstream oss;
                    oss << std::fixed;
                    oss.precision(digits);
                    oss << obj.num;
                    return Value::makeStr(oss.str());
                });
            }
            if(key=="toString"){
                return Value::makeFunc([obj](std::vector<Value> args, EnvPtr) -> Value {
                    int base = args.empty()?10:(int)args[0].toNumber();
                    if(base==10) return Value::makeStr(obj.toString());
                    // convert to other base
                    long long n = (long long)obj.num;
                    if(n==0) return Value::makeStr("0");
                    bool neg=n<0; if(neg) n=-n;
                    std::string r;
                    while(n>0){ r=std::string(1,"0123456789abcdef"[n%base])+r; n/=base; }
                    return Value::makeStr(neg?"-"+r:r);
                });
            }
        }

        return Value::makeUndef();
    }

    Value evalCall(NodePtr node, EnvPtr env){
        // Special case: member call (obj.method(...))
        if(node->children[0]->type==NodeType::MemberExpr){
            auto& mem = node->children[0];
            Value obj = eval(mem->children[0], env);
            std::string key = mem->computed
                ? eval(mem->children[1],env).toString()
                : mem->name;

            std::vector<Value> args;
            for(size_t i=1;i<node->children.size();i++){
                if(node->children[i]->type==NodeType::SpreadExpr){
                    Value sp=eval(node->children[i]->children[0],env);
                    if(sp.isArray()) for(auto& v: *sp.arr) args.push_back(v);
                    else args.push_back(sp);
                } else {
                    args.push_back(eval(node->children[i],env));
                }
            }

            if(obj.isString()){
                return callStringMethod(obj, key, args);
            }
            if(obj.isArray()){
                return callArrayMethod(obj, key, args, env);
            }
            if(obj.isObject()){
                auto it = obj.obj->find(key);
                if(it!=obj.obj->end() && it->second.isFunction()){
                    return (*it->second.fn)(args, env);
                }
                return Value::makeUndef();
            }
            if(obj.isNumber()){
                Value method = evalMember(node->children[0], env);
                if(method.isFunction()) return (*method.fn)(args, env);
            }
            return Value::makeUndef();
        }

        // Normal function call
        Value fn = eval(node->children[0], env);
        std::vector<Value> args;
        for(size_t i=1;i<node->children.size();i++){
            if(node->children[i]->type==NodeType::SpreadExpr){
                Value sp=eval(node->children[i]->children[0],env);
                if(sp.isArray()) for(auto& v: *sp.arr) args.push_back(v);
                else args.push_back(sp);
            } else {
                args.push_back(eval(node->children[i],env));
            }
        }
        if(!fn.isFunction())
            throw std::runtime_error("TypeError: "+node->children[0]->name+" is not a function");
        return (*fn.fn)(args, env);
    }

    Value evalNew(NodePtr node, EnvPtr env){
        Value ctor = eval(node->children[0], env);
        // For Date: special case
        if(node->children[0]->type==NodeType::Identifier && node->children[0]->name=="Date"){
            // Return a Date object (simplified)
            auto obj = std::make_shared<std::map<std::string,Value>>();
            auto now = std::chrono::system_clock::now();
            auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
            (*obj)["__time__"] = Value::makeNum((double)ms);
            (*obj)["getFullYear"] = Value::makeFunc([ms](std::vector<Value>, EnvPtr){
                time_t t=ms/1000; struct tm* tm=gmtime(&t); return Value::makeNum(tm->tm_year+1900);
            });
            (*obj)["getMonth"] = Value::makeFunc([ms](std::vector<Value>, EnvPtr){
                time_t t=ms/1000; struct tm* tm=gmtime(&t); return Value::makeNum(tm->tm_mon);
            });
            (*obj)["getDate"] = Value::makeFunc([ms](std::vector<Value>, EnvPtr){
                time_t t=ms/1000; struct tm* tm=gmtime(&t); return Value::makeNum(tm->tm_mday);
            });
            (*obj)["getDay"] = Value::makeFunc([ms](std::vector<Value>, EnvPtr){
                time_t t=ms/1000; struct tm* tm=gmtime(&t); return Value::makeNum(tm->tm_wday);
            });
            (*obj)["getHours"] = Value::makeFunc([ms](std::vector<Value>, EnvPtr){
                time_t t=ms/1000; struct tm* tm=localtime(&t); return Value::makeNum(tm->tm_hour);
            });
            (*obj)["getMinutes"] = Value::makeFunc([ms](std::vector<Value>, EnvPtr){
                time_t t=ms/1000; struct tm* tm=localtime(&t); return Value::makeNum(tm->tm_min);
            });
            (*obj)["getSeconds"] = Value::makeFunc([ms](std::vector<Value>, EnvPtr){
                time_t t=ms/1000; struct tm* tm=localtime(&t); return Value::makeNum(tm->tm_sec);
            });
            (*obj)["getTime"] = Value::makeFunc([ms](std::vector<Value>, EnvPtr){
                return Value::makeNum((double)ms);
            });
            (*obj)["toISOString"] = Value::makeFunc([ms](std::vector<Value>, EnvPtr){
                time_t t=ms/1000; struct tm* tm=gmtime(&t);
                char buf[32]; strftime(buf,sizeof(buf),"%Y-%m-%dT%H:%M:%S.000Z",tm);
                return Value::makeStr(buf);
            });
            (*obj)["toLocaleDateString"] = Value::makeFunc([ms](std::vector<Value>, EnvPtr){
                time_t t=ms/1000; struct tm* tm=localtime(&t);
                char buf[32]; strftime(buf,sizeof(buf),"%m/%d/%Y",tm);
                return Value::makeStr(buf);
            });
            Value dateObj; dateObj.type=ValueType::Object; dateObj.obj=obj;
            return dateObj;
        }
        // Generic new: call as function, return object
        if(ctor.isFunction()){
            return (*ctor.fn)({}, env);
        }
        return Value::makeObj({});
    }

public:
    Interpreter(){
        globalEnv = std::make_shared<Environment>();
        setupGlobals(globalEnv);
    }

    void run(NodePtr program){
        execBlock(program, globalEnv);
    }
};