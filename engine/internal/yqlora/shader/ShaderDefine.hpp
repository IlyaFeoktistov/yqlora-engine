#pragma once

#include <string>

namespace yqlora {

// Определение препроцессора для шейдера: #define name value. По ним
// варианты одной программы отличаются друг от друга.
struct ShaderDefine {
    std::string name{};
    std::string value{};

    bool operator==(const ShaderDefine&) const = default;
};

} // namespace yqlora
