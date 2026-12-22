#pragma once

#include <jsoncons/json.hpp>

#include "textfile.h"

namespace cpp {

struct module {
    std::string logical_name;
    std::filesystem::path source_path;
};

using names = std::list<std::string>;

using modules = std::list<module>;

struct module_dependency {
    modules requirements;
    modules provides;
};

struct package_dependency {
    module_dependency modules;
    names includes;
};

struct compilation_unit {
    std::filesystem::path path;
    package_dependency dependencies;
};

inline auto scan_package_dependency(std::filesystem::path p, std::size_t depth) {
    package_dependency pd;
    std::ifstream is(p);

    for(auto const&[i, l]: std::views::zip(
                                std::views::iota(std::size_t(0), depth),
                                std::ranges::subrange(textfile::in_it(is), textfile::in_it())
                                )) {
        static std::regex regex_includes("#include\\s+<(.*)>");
        static std::regex regex_modules("import\\s+([^;]*);.*");
        std::smatch m;
        std::regex_match(l, m, regex_modules);
        if(m.size() >= 2)
            pd.modules.requirements.push_back({m[1].str(), {}});
        std::regex_match(l, m, regex_includes);
        if(m.size() == 2)
            pd.includes.push_back(m[1].str());
     }
    return pd;
}

inline auto read_module_dependencies(std::filesystem::path p) {
    module_dependency md;
    std::ifstream is(p);
    auto json = jsoncons::json::parse(is);
    if(!json.is_object() || !json.contains("rules") || !json.at("rules").is_array())
        return md;
    for(auto const& rule : json.at("rules").array_range()) {
        if(rule.contains("requires") && rule.at("requires").is_array()) {
            for(auto const& module : rule.at("requires").array_range()) {
                if(!module.is_object() || !module.contains("logical-name") || !module.at("logical-name").is_string())
                    continue;
                md.requirements.push_back({module.at("logical-name").as<std::string>(), {}});
                if(module.contains("source-path") && module.at("source-path").is_string())
                    md.requirements.back().source_path = module.at("source-path").as<std::string>();
            }
        }
        if(rule.contains("provides") && rule.at("provides").is_array()) {
            for(auto const& module : rule.at("provides").array_range()) {
                if(!module.is_object() || !module.contains("logical-name") || !module.at("logical-name").is_string())
                    continue;
                md.provides.push_back({module.at("logical-name").as<std::string>(), {}});
                if(module.contains("source-path") && module.at("source-path").is_string())
                    md.provides.back().source_path = module.at("source-path").as<std::string>();
            }
        }
    }
    return md;
}

inline auto read_module_dependencies(auto const& compiler, std::filesystem::path source, std::filesystem::path p) {
    auto r = compiler.scan_module_dependencies(source, p);
    if(r != EXIT_SUCCESS) {
        std::println("Compiler dependency scan failed for {:}", source.string());
        textfile::cat(compiler.get_build_log());
        return std::optional<module_dependency>{};
    }
    return std::optional<module_dependency>{read_module_dependencies(p)};
}

} // cpp
