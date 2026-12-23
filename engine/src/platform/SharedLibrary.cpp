#include "yqlora/platform/SharedLibrary.hpp"

#include "yqlora/core/Utf8Path.hpp"

#include <SDL3/SDL.h>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace yqlora::platform {

namespace {

SDL_SharedObject* loadObject(const std::filesystem::path& path)
{
#if defined(_WIN32)
    // Файл, который не библиотека (или не той разрядности), Windows иначе
    // показывает системным окном "Bad Image" и ждёт, пока его закроют:
    // игра и тесты висят. Причина и так уходит в error() и в лог.
    DWORD previous = 0;
    SetThreadErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX, &previous);
    SDL_SharedObject* handle = SDL_LoadObject(toUtf8(path).c_str());
    SetThreadErrorMode(previous, nullptr);

    return handle;
#else
    return SDL_LoadObject(toUtf8(path).c_str());
#endif
}

} // namespace

SharedLibrary::SharedLibrary(const std::filesystem::path& path)
    : m_handle(loadObject(path))
{
    if (!m_handle) {
        m_error = SDL_GetError();
    }
}

SharedLibrary::~SharedLibrary()
{
    if (m_handle) {
        SDL_UnloadObject(m_handle);
    }
}

SharedLibrary::Function SharedLibrary::function(const char* name) const
{
    return m_handle ? SDL_LoadFunction(m_handle, name) : nullptr;
}

std::string sharedLibraryFileName(std::string_view name)
{
#if defined(_WIN32)
    return std::string(name) + ".dll";
#elif defined(__APPLE__)
    return "lib" + std::string(name) + ".dylib";
#else
    return "lib" + std::string(name) + ".so";
#endif
}

} // namespace yqlora::platform
