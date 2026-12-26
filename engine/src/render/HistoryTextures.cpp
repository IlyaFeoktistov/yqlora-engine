#include "yqlora/render/HistoryTextures.hpp"

#include <algorithm>

namespace yqlora {

HistoryTextures::Acquired HistoryTextures::acquire(const HistoryKey& key, const rhi::TextureDesc& desc)
{
    auto it = std::ranges::find_if(m_entries, [&](const Entry& entry) {
        return entry.target == key.target && entry.camera == key.camera && entry.name == key.name;
    });
    if (it == m_entries.end()) {
        Entry added;
        added.target = key.target;
        added.camera = key.camera;
        added.name = std::string(key.name);
        m_entries.push_back(std::move(added));
        it = std::prev(m_entries.end());
    }
    Entry& entry = *it;
    bool fresh = false;
    if (!entry.textures[0] || !rhi::sameTextureKind(entry.textures[0]->desc(), desc)) {
        entry.textures[0] = m_device.createTexture(desc);
        entry.textures[1] = m_device.createTexture(desc);
        fresh = true;
    } else if (entry.lastUsedFrame + 1 < m_frame) {
        fresh = true;
    }
    // Новый кадр - роли меняются; в том же кадре - те же текстуры.
    if (fresh || entry.lastUsedFrame != m_frame) {
        entry.latest = 1 - entry.latest;
    }
    entry.lastUsedFrame = m_frame;

    return {*entry.textures[1 - entry.latest], *entry.textures[entry.latest], fresh};
}

void HistoryTextures::endFrame()
{
    ++m_frame;
    std::erase_if(m_entries, [&](const Entry& entry) {
        return m_frame - entry.lastUsedFrame > kUnusedFramesToKeep;
    });
}

} // namespace yqlora
