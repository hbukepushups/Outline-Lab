#include <Geode/Geode.hpp>
#include <Geode/ui/GeodeUI.hpp>
#include <Geode/modify/CCSprite.hpp>
#include <Geode/modify/SimplePlayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/GJGarageLayer.hpp>
using namespace geode::prelude;

static char const* VERT = R"(
attribute vec4 a_position; attribute vec2 a_texCoord; attribute vec4 a_color;
varying vec4 v_col; varying vec2 v_uv; varying vec2 v_pos;
void main() { gl_Position = CC_MVPMatrix * a_position; v_col = a_color; v_uv = a_texCoord; v_pos = a_position.xy; }
)";

static char const* FRAG = R"(
varying vec4 v_col; varying vec2 v_uv; varying vec2 v_pos;
uniform vec3 u_c[4]; uniform vec2 u_half;
uniform float u_on, u_white, u_n, u_style, u_angle;
void main() {
    vec4 tex = texture2D(CC_Texture0, v_uv);
    vec4 src = tex * v_col;
    if (u_on < .5) { gl_FragColor = src; return; }
    if (u_white > .5) src = tex * v_col.a;
    vec2 q = vec2(v_pos.x - u_half.x, u_half.y - v_pos.y) / 30.;
    vec2 d = vec2(cos(u_angle), sin(u_angle));
    float t = clamp(dot(q, d) / (abs(d.x) + abs(d.y)) + .5, 0., .999);
    vec3 g;
    if (u_style < .5) {
        float s = t * (u_n - 1.);
        int i = int(floor(s));
        g = mix(u_c[i], u_c[i < 3 ? i + 1 : 3], fract(s));
    } else if (u_style < 1.5) {
        g = u_c[int(floor(t * u_n))];
    } else {
        vec2 p = clamp(q + .5, 0., 1.);
        g = mix(mix(u_c[0], u_c[1], p.x), mix(u_c[3], u_c[2], p.x), p.y);
    }
    vec3 c = src.rgb / max(src.a, .001);
    float lo = min(c.r, min(c.g, c.b)), hi = max(c.r, max(c.g, c.b));
    vec3 o = lo + (c - lo) * .5 + g * (1. - hi + (hi - lo) * .5);
    gl_FragColor = vec4(o * src.a, src.a);
}
)";

static CCGLProgram* program() {
    static CCGLProgram* p = nullptr;
    if (p) return p;
    p = new CCGLProgram();
    p->initWithVertexShaderByteArray(VERT, FRAG);
    p->addAttribute(kCCAttributeNamePosition, kCCVertexAttrib_Position);
    p->addAttribute(kCCAttributeNameColor, kCCVertexAttrib_Color);
    p->addAttribute(kCCAttributeNameTexCoord, kCCVertexAttrib_TexCoords);
    p->link();
    p->updateUniforms();
    return p;
}

static void mark(std::initializer_list<CCSprite*> sprites) {
    for (auto s : sprites) if (s) s->setShaderProgram(program());
}

static void num(char const* name, float v) {
    program()->setUniformLocationWith1f(program()->getUniformLocationForName(name), v);
}

// read the settings once per frame
static void upload() {
    static unsigned int last = 0;
    auto frame = CCDirector::get()->getTotalFrames();
    if (frame == last) return;
    last = frame;
    auto mod = Mod::get();
    int n = static_cast<int>(mod->getSettingValue<int64_t>("count"));
    float cols[12];
    for (int i = 0; i < 4; i++) {
        auto c = mod->getSettingValue<ccColor3B>(fmt::format("colour{}", i % n + 1));
        cols[i*3] = c.r / 255.f; cols[i*3+1] = c.g / 255.f; cols[i*3+2] = c.b / 255.f;
    }
    program()->setUniformLocationWith3fv(program()->getUniformLocationForName("u_c"), cols, 4);
    auto style = mod->getSettingValue<std::string>("style");
    num("u_on", mod->getSettingValue<bool>("enabled"));
    num("u_white", mod->getSettingValue<bool>("white"));
    num("u_n", n);
    num("u_style", style == "Smooth" ? 0 : style == "Corners" ? 2 : 1);
    num("u_angle", mod->getSettingValue<int64_t>("angle") * 3.14159f / 180.f);
}

class $modify(CCSprite) {
    void draw() {
        if (this->getShaderProgram() == program()) {
            program()->use();
            upload();
            auto size = this->getContentSize();
            program()->setUniformLocationWith2f(program()->getUniformLocationForName("u_half"), size.width / 2, size.height / 2);
        }
        CCSprite::draw();
    }
};

class $modify(SimplePlayer) {
    void updatePlayerFrame(int id, IconType type) {
        SimplePlayer::updatePlayerFrame(id, type);
        mark({m_firstLayer, m_secondLayer, m_birdDome, m_detailSprite});
    }
};

class $modify(PlayerObject) {
    bool init(int player, int ship, GJBaseGameLayer* game, CCLayer* layer, bool playLayer) {
        if (!PlayerObject::init(player, ship, game, layer, playLayer)) return false;
        mark({m_iconSprite, m_iconSpriteSecondary, m_iconSpriteWhitener,
              m_vehicleSprite, m_vehicleSpriteSecondary, m_vehicleSpriteWhitener});
        return true;
    }
};

class $modify(ChromaGarage, GJGarageLayer) {
    bool init() {
        if (!GJGarageLayer::init()) return false;
        if (auto menu = this->getChildByID("shards-menu")) {
            auto icon = CCSprite::create("cube.png"_spr);
            icon->setScale(35.f / icon->getContentSize().width);
            auto button = CCMenuItemSpriteExtra::create(icon, this, menu_selector(ChromaGarage::onChroma));
            button->setID("chroma-button"_spr);
            menu->addChild(button);
            menu->updateLayout();
        }
        return true;
    }
    void onChroma(CCObject*) { openSettingsPopup(Mod::get()); }
};
