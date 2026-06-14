#pragma once
#include "value.h"
#include <unordered_map>
#include <stdexcept>
#include <memory>
#include <string>

class Environment {
    std::unordered_map<std::string, Value> vars;
    std::shared_ptr<Environment>           parent;
public:
    Environment(std::shared_ptr<Environment> parent = nullptr) : parent(parent) {}

    // Declare in current scope
    void declare(const std::string& name, Value val){
        vars[name] = std::move(val);
    }

    // Get — walks up scope chain
    Value get(const std::string& name) const {
        auto it = vars.find(name);
        if(it != vars.end()) return it->second;
        if(parent) return parent->get(name);
        throw std::runtime_error("ReferenceError: " + name + " is not defined");
    }

    // Set — walks up scope chain to find where it was declared
    void set(const std::string& name, Value val){
        auto it = vars.find(name);
        if(it != vars.end()){ it->second = std::move(val); return; }
        if(parent){ parent->set(name, std::move(val)); return; }
        // auto-declare at top level (like var in sloppy mode)
        vars[name] = std::move(val);
    }

    bool has(const std::string& name) const {
        if(vars.count(name)) return true;
        if(parent) return parent->has(name);
        return false;
    }

    std::shared_ptr<Environment> getParent(){ return parent; }
};
