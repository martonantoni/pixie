#pragma once

struct cTextureBindings
{
    std::vector<std::pair<int, tIntrusivePtr<cTexture>>> mBindings; // d3d register - texture pairs
    bool operator==(const cTextureBindings& other) const = delete;
    bool operator!=(const cTextureBindings& other) const = delete;
    void setSlot(int index, tIntrusivePtr<cTexture> texture);
    void merge(const cTextureBindings& other);
};