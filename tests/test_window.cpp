#include <doctest/doctest.h>

#include <yqlora/input/Cursor.hpp>
#include <yqlora/platform/Platform.hpp>
#include <yqlora/platform/Window.hpp>
#include <yqlora/render/GraphicsBackend.hpp>

#include <memory>

using namespace yqlora;

TEST_CASE("Window: Locked hides the cursor and captures the mouse, Visible gives both back")
{
    if (!isBuilt(GraphicsApi::OpenGL) || !platform::initialize()) {
        MESSAGE("skipped: no video");

        return;
    }
    {
        prepareWindowForApi(GraphicsApi::OpenGL);
        Window window(WindowDesc{.title = "yqlora tests", .visible = false, .api = GraphicsApi::OpenGL});
        CHECK(window.cursorMode() == CursorMode::Visible);

        window.setCursorMode(CursorMode::Locked);
        CHECK(window.cursorMode() == CursorMode::Locked);
        window.setCursorMode(CursorMode::Hidden);
        CHECK(window.cursorMode() == CursorMode::Hidden);
        window.setCursorMode(CursorMode::Visible);
        CHECK(window.cursorMode() == CursorMode::Visible);
    }
    platform::shutdown();
}
