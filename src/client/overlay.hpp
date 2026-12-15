#pragma once
#include "view.hpp"
#include <array>
#include <cstdint>
#include <vector>
#include <string_view>

namespace undertow {
struct UiVertex {glm::vec2 pos,uv;glm::vec4 color;};
class Overlay {
public:
    static constexpr int side=1024;
    Overlay();
    const std::vector<std::uint8_t>& pixels() const {return atlas;}
    const std::vector<UiVertex>& draw(const View&,int width,int height,bool contested=false,const World* world=nullptr);
private:
    struct Glyph {glm::vec2 a,b;float advance;};
    std::array<Glyph,128> glyphs{};
    std::vector<std::uint8_t> atlas;
    std::vector<UiVertex> verts;
    void quad(glm::vec2 a,glm::vec2 b,glm::vec4 color,glm::vec2 uv0={0,0},glm::vec2 uv1={0,0});
    void line(glm::vec2 a,glm::vec2 b,glm::vec4 color,float weight=1);
    void arc(glm::vec2 c,float r,float from,float to,glm::vec4 col,float weight);
    void text(std::string_view str,glm::vec2 p,float size,glm::vec4 color,float align=.5f,float tracking=0);
};
} // namespace undertow
