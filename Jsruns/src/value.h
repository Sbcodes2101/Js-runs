#pragma once
#include <string>
#include <vector>
#include <map>
#include <memory>
#include <functional>
#include <variant>
#include <iostream>
#include <cmath>
#include <sstream>

struct Value;
struct Environment;
struct Node;

using ValuePtr = std::shared_ptr<Value>;
using EnvPtr  = std::shared_ptr<Environment>;
using NodePtr = std::shared_ptr<Node>;

// Forward-declare the function signature used for built-ins AND JS functions
using JSFunction = std::function<Value(std::vector<Value>, EnvPtr)>;

// ─── Value ────────────────────────────────────────────────────────────────────
enum class ValueType { Number, String, Bool, Null, Undefined, Array, Object, Function };

struct Value {
    ValueType type = ValueType::Undefined;

    double                          num   = 0;
    std::string                     str;
    bool                            b     = false;
    std::shared_ptr<std::vector<Value>>              arr;
    std::shared_ptr<std::map<std::string,Value>>     obj;
    std::shared_ptr<JSFunction>                      fn;

    // ── constructors ──
    Value() : type(ValueType::Undefined) {}
    static Value makeNull()      { Value v; v.type = ValueType::Null;      return v; }
    static Value makeUndef()     { Value v; v.type = ValueType::Undefined; return v; }
    static Value makeNum(double n){ Value v; v.type = ValueType::Number; v.num = n; return v; }
    static Value makeBool(bool b_){ Value v; v.type = ValueType::Bool;   v.b   = b_; return v; }
    static Value makeStr(const std::string& s){ Value v; v.type = ValueType::String; v.str = s; return v; }
    static Value makeArr(std::vector<Value> a){
        Value v; v.type = ValueType::Array;
        v.arr = std::make_shared<std::vector<Value>>(std::move(a));
        return v;
    }
    static Value makeObj(std::map<std::string,Value> o){
        Value v; v.type = ValueType::Object;
        v.obj = std::make_shared<std::map<std::string,Value>>(std::move(o));
        return v;
    }
    static Value makeFunc(JSFunction f){
        Value v; v.type = ValueType::Function;
        v.fn = std::make_shared<JSFunction>(std::move(f));
        return v;
    }

    // ── truthiness ──
    bool isTruthy() const {
        switch(type){
            case ValueType::Bool:      return b;
            case ValueType::Number:    return num != 0 && !std::isnan(num);
            case ValueType::String:    return !str.empty();
            case ValueType::Null:      return false;
            case ValueType::Undefined: return false;
            default:                   return true;
        }
    }

    // ── to string (for console.log) ──
    std::string toString() const {
        switch(type){
            case ValueType::Number: {
                if(std::isnan(num)) return "NaN";
                if(std::isinf(num)) return num>0?"Infinity":"-Infinity";
                // print integer-valued doubles without decimal point
                if(num == std::floor(num) && std::abs(num) < 1e15)
                    return std::to_string((long long)num);
                std::ostringstream oss; oss << num; return oss.str();
            }
            case ValueType::String:    return str;
            case ValueType::Bool:      return b ? "true" : "false";
            case ValueType::Null:      return "null";
            case ValueType::Undefined: return "undefined";
            case ValueType::Function:  return "[Function]";
            case ValueType::Array: {
                std::string s;
                for(size_t i=0;i<arr->size();i++){
                    if(i) s+=",";
                    s+=(*arr)[i].toString();
                }
                return s;
            }
            case ValueType::Object: {
                std::string s = "[object Object]";
                return s;
            }
        }
        return "";
    }

    // ── toNumber ──
    double toNumber() const {
        switch(type){
            case ValueType::Number:    return num;
            case ValueType::Bool:      return b ? 1 : 0;
            case ValueType::String:    try { return std::stod(str); } catch(...){ return std::nan(""); }
            case ValueType::Null:      return 0;
            default:                   return std::nan("");
        }
    }

    bool isNumber()   const { return type == ValueType::Number; }
    bool isString()   const { return type == ValueType::String; }
    bool isBool()     const { return type == ValueType::Bool; }
    bool isNull()     const { return type == ValueType::Null; }
    bool isUndef()    const { return type == ValueType::Undefined; }
    bool isArray()    const { return type == ValueType::Array; }
    bool isObject()   const { return type == ValueType::Object; }
    bool isFunction() const { return type == ValueType::Function; }
};
