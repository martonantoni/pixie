#include "StdAfx.h"
#include "pixie/pixie/i_pixie.h"
#include "pixie/pixie/2dEngine/sprite_renderer.h"

bool gUseMRT = true;

void cSpriteRenderer::Init()
{
    mDefaultVertexShader = theShaderManager->vertexShader("default");
    mDefaultPixelShader = theShaderManager->pixelShader("default");

    mMaxSpritesPerFlush = theGlobalConfig->get<int>("pixie_system.sprite_renderer.max_sprites_per_flush");
    ASSERT(mMaxSpritesPerFlush);

    mPixieDevice = cDevice::Get();
    mDevice = mPixieDevice->GetD3DObject();
    mDeviceContext = mPixieDevice->GetDeviceContext();

    D3D11_BUFFER_DESC vertexBufferDesc = {};
    vertexBufferDesc.ByteWidth = mMaxSpritesPerFlush * 4 * sizeof(cSpriteVertexData);
    vertexBufferDesc.Usage = D3D11_USAGE_DYNAMIC;
    vertexBufferDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    vertexBufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    D3V(mDevice->CreateBuffer(&vertexBufferDesc, nullptr, &mVertexBuffer));

    std::vector<uint16_t> indices(static_cast<size_t>(mMaxSpritesPerFlush) * 6);
    for (int vertex = 0, index = 0; vertex < mMaxSpritesPerFlush * 4; vertex += 4, index += 6)
    {
        indices[index] = static_cast<uint16_t>(vertex);
        indices[index + 1] = static_cast<uint16_t>(vertex + 2);
        indices[index + 2] = static_cast<uint16_t>(vertex + 3);
        indices[index + 3] = static_cast<uint16_t>(vertex);
        indices[index + 4] = static_cast<uint16_t>(vertex + 1);
        indices[index + 5] = static_cast<uint16_t>(vertex + 2);
    }

    D3D11_BUFFER_DESC indexBufferDesc = {};
    indexBufferDesc.ByteWidth = mMaxSpritesPerFlush * 6 * sizeof(uint16_t);
    indexBufferDesc.Usage = D3D11_USAGE_IMMUTABLE;
    indexBufferDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;
    D3D11_SUBRESOURCE_DATA indexData = {};
    indexData.pSysMem = indices.data();
    D3V(mDevice->CreateBuffer(&indexBufferDesc, &indexData, &mIndexBuffer));

    D3D11_BUFFER_DESC constantBufferDesc = {};
    constantBufferDesc.ByteWidth = sizeof(cShaderConstants);
    constantBufferDesc.Usage = D3D11_USAGE_DYNAMIC;
    constantBufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    constantBufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    D3V(mDevice->CreateBuffer(&constantBufferDesc, nullptr, &mShaderConstants));

    D3D11_SAMPLER_DESC samplerDesc = {};
    samplerDesc.Filter = D3D11_FILTER_ANISOTROPIC;
    samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
    samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
    samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
    samplerDesc.MaxAnisotropy = 16;
    samplerDesc.ComparisonFunc = D3D11_COMPARISON_NEVER;
    samplerDesc.MinLOD = 0;
    samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;
    D3V(mDevice->CreateSamplerState(&samplerDesc, &mSamplerSates.mAnisotropicWrap));
    samplerDesc.Filter = D3D11_FILTER_ANISOTROPIC;
    D3V(mDevice->CreateSamplerState(&samplerDesc, &mSamplerSates.mLinearWrap));
    samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    D3V(mDevice->CreateSamplerState(&samplerDesc, &mSamplerSates.mLinearClamp));
    samplerDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
    D3V(mDevice->CreateSamplerState(&samplerDesc, &mSamplerSates.mPointClamp));
    samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
    samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
    samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
    D3V(mDevice->CreateSamplerState(&samplerDesc, &mSamplerSates.mPointWrap));

    D3D11_BLEND_DESC blendDesc = {};
    blendDesc.RenderTarget[0].BlendEnable = TRUE;
    blendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    blendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    blendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
    blendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    D3V(mDevice->CreateBlendState(&blendDesc, &mNormalBlendState));

    blendDesc.RenderTarget[0].BlendEnable = FALSE;
    D3V(mDevice->CreateBlendState(&blendDesc, &mCopySourceBlendState));

    // When MRT is enabled, RT1 uses source alpha as sprite coverage.
    // RT0's blending is deliberately left unchanged.
    blendDesc.IndependentBlendEnable = TRUE;
    blendDesc.RenderTarget[1] = blendDesc.RenderTarget[0];
    auto& emission = blendDesc.RenderTarget[1];
    emission.BlendEnable = TRUE;
    emission.SrcBlend = D3D11_BLEND_SRC_ALPHA;
    emission.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    emission.BlendOp = D3D11_BLEND_OP_ADD;
    emission.SrcBlendAlpha = D3D11_BLEND_ONE;
    emission.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    emission.BlendOpAlpha = D3D11_BLEND_OP_ADD;
    D3V(mDevice->CreateBlendState(&blendDesc, &mMRTCopySourceBlendState));

    blendDesc.RenderTarget[0].BlendEnable = TRUE;
    D3V(mDevice->CreateBlendState(&blendDesc, &mMRTNormalBlendState));

    D3D11_RASTERIZER_DESC rasterizerDesc = {};
    rasterizerDesc.FillMode = D3D11_FILL_SOLID;
    rasterizerDesc.CullMode = D3D11_CULL_NONE;
    rasterizerDesc.DepthClipEnable = TRUE;
    rasterizerDesc.ScissorEnable = TRUE;
    D3V(mDevice->CreateRasterizerState(&rasterizerDesc, &mRasterizerState));

    mIsInitDone = true;
}

void cSpriteRenderer::UpdateBlending(cSpriteRenderInfo::eBlendingMode BlendingMode)
{
    ID3D11BlendState *blendState = nullptr;
    switch (BlendingMode)
    {
    case cSpriteRenderInfo::Blend_Normal:
        blendState = mMRTActive ? mMRTNormalBlendState : mNormalBlendState;
        break;
    case cSpriteRenderInfo::Blend_CopySource:
        blendState = mMRTActive ? mMRTCopySourceBlendState : mCopySourceBlendState;
        break;
    case cSpriteRenderInfo::Invalid_Blend_Mode:
        ASSERT(false);
        return;
    }

    const float blendFactor[4] = { 0, 0, 0, 0 };
    mDeviceContext->OMSetBlendState(blendState, blendFactor, 0xffffffff);
}

cSpriteRenderer::~cSpriteRenderer()
{
    mIsUnderDestruction = true;

    releaseEmissionTarget();
    if (mMRTCopySourceBlendState) mMRTCopySourceBlendState->Release();
    if (mMRTNormalBlendState) mMRTNormalBlendState->Release();
    if (mRasterizerState) mRasterizerState->Release();
    if (mCopySourceBlendState) mCopySourceBlendState->Release();
    if (mNormalBlendState) mNormalBlendState->Release();
    if (mSamplerState) mSamplerState->Release();
    if (mShaderConstants) mShaderConstants->Release();
    if (mIndexBuffer) mIndexBuffer->Release();
    if (mVertexBuffer) mVertexBuffer->Release();
}

void cSpriteRenderer::Rotate(cFloatPoint &Point, cFloatPoint Center, float s, float c)
{
    Point -= Center;
    cFloatPoint Rotated(Point.x * c - Point.y * s, Point.x * s + Point.y * c);
    Point = Rotated;
    Point += Center;
}

bool cSpriteRenderer::compareTextureBindings(const cTextureBindings& a, const cTextureBindings& b)
{
// we need to compare the shader resource views, because of atlas textures (same resource, but different texture objs)
    if (a.mBindings.size() != b.mBindings.size())
        return false;
// both of these are sorted by slot index, so we can compare them in order
    for (auto&& [aBinding, bBinding] : std::views::zip(a.mBindings, b.mBindings))
    {
        if (aBinding.first != bBinding.first)
            return false;
        if (aBinding.second->shaderResourceView() != bBinding.second->shaderResourceView())
            return false;
    }
    return true;
}


void cSpriteRenderer::updateRenderState(cRenderState& renderState, const cSpriteRenderInfo& renderInfo)
{
    if(renderInfo.mBlendingMode != renderState.LastBlendingMode)
    {
        ++renderState.StateChangeCount;
        flushBuffer(renderState.batchVertices, renderState.NumberOfBatchedVertices, true);
        renderState.LastBlendingMode = renderInfo.mBlendingMode;
        UpdateBlending(renderState.LastBlendingMode);
    }
    ID3D11PixelShader* pixelShader = renderInfo.mShader ? renderInfo.mShader->shader() : mDefaultPixelShader->shader();
    if(pixelShader != renderState.PixelShader)
    {
        ++renderState.StateChangeCount;
        flushBuffer(renderState.batchVertices, renderState.NumberOfBatchedVertices, true);
        renderState.PixelShader = pixelShader;
        mDeviceContext->PSSetShader(renderState.PixelShader, nullptr, 0);
    }
    if (!compareTextureBindings(*renderInfo.mTextureBindings, renderState.mTextureBindings))
    {
        ++renderState.TextureChangeCount;
        flushBuffer(renderState.batchVertices,
            renderState.NumberOfBatchedVertices, true);

        const auto& oldBindings = renderState.mTextureBindings.mBindings;
        const auto& newBindings = renderInfo.mTextureBindings->mBindings;

        auto oldIt = oldBindings.begin();
        auto newIt = newBindings.begin();

        ID3D11ShaderResourceView* nullSRV = nullptr;
        ASSERT(std::is_sorted(oldBindings.begin(), oldBindings.end()));
        ASSERT(std::is_sorted(newBindings.begin(), newBindings.end()));
 
        while (oldIt != oldBindings.end() || newIt != newBindings.end())
        {
            if (newIt == newBindings.end() || (oldIt != oldBindings.end() && oldIt->first < newIt->first))
            {
                // Slot is no longer used.
                mDeviceContext->PSSetShaderResources(oldIt->first, 1, &nullSRV);
                ++oldIt;
            }
            else if (oldIt == oldBindings.end() || newIt->first < oldIt->first)
            {
                // Newly used slot.
                auto texture = newIt->second->shaderResourceView();
                mDeviceContext->PSSetShaderResources(newIt->first, 1, &texture);
                ++newIt;
            }
            else
            {
                // Same slot, bind only if the texture has changed.
                if (oldIt->second->shaderResourceView() != newIt->second->shaderResourceView())
                {
                    auto texture = newIt->second->shaderResourceView();
                    mDeviceContext->PSSetShaderResources(newIt->first, 1, &texture);
                }
                ++oldIt;
                ++newIt;
            }
        }

        renderState.mTextureBindings = *renderInfo.mTextureBindings;
    }
}


void cSpriteRenderer::renderSprites(cPixieWindow& window, cRenderState& renderState)
{
    const auto [useClipping, clippingRect] = window.getSpriteClipping();
    if (useClipping != mUseClipping || (useClipping && clippingRect != mClippingRect))
    {
        flushBuffer(renderState.batchVertices, renderState.NumberOfBatchedVertices, true);
        mUseClipping = useClipping;
        mClippingRect = clippingRect;

        D3D11_RECT rect = {};
        if (mUseClipping)
        {
            rect.left = clippingRect.left();
            rect.right = clippingRect.right();
            rect.top = clippingRect.top();
            rect.bottom = clippingRect.bottom();
        }
        else
        {
            rect.left = 0;
            rect.top = 0;
            rect.right = mRenderSurfaceWidth;
            rect.bottom = mRenderSurfaceHeight;
        }
        mDeviceContext->RSSetScissorRects(1, &rect);
    }
    cTextureRect textureRects[4];
    for (auto& sprite : window.mSprites)
    {
        const cSpriteRenderInfo RenderInfo = sprite->GetRenderInfo();
        if (!RenderInfo.mEnableRender)
            continue;

        for (int i = 0; i < 4; ++i)
        {
            textureRects[i].mTop = textureRects[i].mLeft = 0.0f;
            textureRects[i].mBottom = textureRects[i].mRight = 1.0f;
        }
        for (int i = 0; i < 4; ++i)
        {
            if (RenderInfo.mTextureBindings->mBindings.size() > i)
            {
                int slot = RenderInfo.mTextureBindings->mBindings[i].first;
                if (slot <= 3)
                {
                    textureRects[slot] = RenderInfo.mTextureBindings->mBindings[i].second->GetTextureInfo();
                }
            }
        }
        auto& batchVertices = renderState.batchVertices;
        auto& NumberOfBatchedVertices = renderState.NumberOfBatchedVertices;


        updateRenderState(renderState, RenderInfo);

        ++renderState.SpriteCount;
        cFloatPoint TopLeft(RenderInfo.mRect.topLeft());
        cFloatPoint TopRight(RenderInfo.mRect.topRight());
        cFloatPoint BottomLeft(RenderInfo.mRect.bottomLeft());
        cFloatPoint BottomRight(RenderInfo.mRect.bottomRight());

        // D3D11 pixel centers differ from D3D9. Keep the old inclusive cRect
        // semantics, but remove the D3D9 -0.5 half-pixel correction.
        TopRight += cFloatPoint(1.0f, 0.0f);
        BottomLeft += cFloatPoint(0.0f, 1.0f);
        BottomRight += cFloatPoint(1.0f, 1.0f);

        if (RenderInfo.mRotation)
        {
            cFloatPoint Center(RenderInfo.mRect.center());
            float Rad = RenderInfo.mRotation * 3.14159265358979323846f / 180.0f;
            float s = sin(Rad);
            float c = cos(Rad);
            Rotate(TopLeft, Center, s, c);
            Rotate(TopRight, Center, s, c);
            Rotate(BottomLeft, Center, s, c);
            Rotate(BottomRight, Center, s, c);
        }

        float width = static_cast<float>(RenderInfo.mRect.width());
        float height = static_cast<float>(RenderInfo.mRect.height());

        batchVertices[NumberOfBatchedVertices].color = RenderInfo.mColor.GetARGBColor();
        batchVertices[NumberOfBatchedVertices].x = TopLeft.x;
        batchVertices[NumberOfBatchedVertices].y = TopLeft.y;
        for (int i = 0; i < 4; ++i)
        {
            batchVertices[NumberOfBatchedVertices].textureCoord[i] = textureRects[i].topLeft();
        }
        batchVertices[NumberOfBatchedVertices].edgeDistances[0] = 0.0f; // Top edge distance
        batchVertices[NumberOfBatchedVertices].edgeDistances[1] = 0.0f; // Right edge distance
        batchVertices[NumberOfBatchedVertices].edgeDistances[2] = width; // Bottom edge distance
        batchVertices[NumberOfBatchedVertices].edgeDistances[3] = height; // Left edge distance 
        std::copy(std::begin(RenderInfo.mShaderParameters), std::end(RenderInfo.mShaderParameters),
            batchVertices[NumberOfBatchedVertices].mShaderParameters);

        batchVertices[NumberOfBatchedVertices + 1].color = RenderInfo.mColor.GetARGBColor();
        batchVertices[NumberOfBatchedVertices + 1].x = TopRight.x;
        batchVertices[NumberOfBatchedVertices + 1].y = TopRight.y;
        for (int i = 0; i < 4; ++i)
        {
            batchVertices[NumberOfBatchedVertices + 1].textureCoord[i] = textureRects[i].topRight();
        }
        batchVertices[NumberOfBatchedVertices + 1].edgeDistances[0] = width; // Top edge distance
        batchVertices[NumberOfBatchedVertices + 1].edgeDistances[1] = 0.0f; // Right edge distance
        batchVertices[NumberOfBatchedVertices + 1].edgeDistances[2] = 0.0f; // Bottom edge distance
        batchVertices[NumberOfBatchedVertices + 1].edgeDistances[3] = height; // Left edge distance
        std::copy(std::begin(RenderInfo.mShaderParameters), std::end(RenderInfo.mShaderParameters),
            batchVertices[NumberOfBatchedVertices + 1].mShaderParameters);

        batchVertices[NumberOfBatchedVertices + 2].color = RenderInfo.mColor.GetARGBColor();
        batchVertices[NumberOfBatchedVertices + 2].x = BottomRight.x;
        batchVertices[NumberOfBatchedVertices + 2].y = BottomRight.y;
        for (int i = 0; i < 4; ++i)
        {
            batchVertices[NumberOfBatchedVertices + 2].textureCoord[i] = textureRects[i].bottomRight();
        }
        batchVertices[NumberOfBatchedVertices + 2].edgeDistances[0] = width; // Top edge distance
        batchVertices[NumberOfBatchedVertices + 2].edgeDistances[1] = height; // Right edge distance
        batchVertices[NumberOfBatchedVertices + 2].edgeDistances[2] = 0.0f; // Bottom edge distance
        batchVertices[NumberOfBatchedVertices + 2].edgeDistances[3] = 0.0f; // Left edge distance
        std::copy(std::begin(RenderInfo.mShaderParameters), std::end(RenderInfo.mShaderParameters),
            batchVertices[NumberOfBatchedVertices + 2].mShaderParameters);

        batchVertices[NumberOfBatchedVertices + 3].color = RenderInfo.mColor.GetARGBColor();
        batchVertices[NumberOfBatchedVertices + 3].x = BottomLeft.x;
        batchVertices[NumberOfBatchedVertices + 3].y = BottomLeft.y;
        for (int i = 0; i < 4; ++i)
        {
            batchVertices[NumberOfBatchedVertices + 3].textureCoord[i] = textureRects[i].bottomLeft();
        }
        batchVertices[NumberOfBatchedVertices + 3].edgeDistances[0] = 0.0f; // Top edge distance
        batchVertices[NumberOfBatchedVertices + 3].edgeDistances[1] = height; // Right edge distance
        batchVertices[NumberOfBatchedVertices + 3].edgeDistances[2] = width; // Bottom edge distance
        batchVertices[NumberOfBatchedVertices + 3].edgeDistances[3] = 0.0f; // Left edge distance
        std::copy(std::begin(RenderInfo.mShaderParameters), std::end(RenderInfo.mShaderParameters),
            batchVertices[NumberOfBatchedVertices + 3].mShaderParameters);

        NumberOfBatchedVertices += 4;

        if (NumberOfBatchedVertices > (mMaxSpritesPerFlush - 1) * 4)
            flushBuffer(batchVertices, NumberOfBatchedVertices, true);
    }

    for (auto& subWindow : window.mSubWindows | std::views::reverse)
        renderSprites(*subWindow, renderState);
}

void cSpriteRenderer::RenderSprites()
{
    cRenderState renderState;
    renderState.PixelShader = mDefaultPixelShader->shader();

    D3D11_MAPPED_SUBRESOURCE mapped = {};
    D3V(mDeviceContext->Map(mVertexBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped));
    renderState.batchVertices = static_cast<cSpriteVertexData *>(mapped.pData);

    UINT stride = sizeof(cSpriteVertexData);
    UINT offset = 0;
    mDeviceContext->IASetVertexBuffers(0, 1, &mVertexBuffer, &stride, &offset);
    mDeviceContext->IASetIndexBuffer(mIndexBuffer, DXGI_FORMAT_R16_UINT, 0);

    // Bind global pixel-shader constant buffers.
    //for (const auto& provider : theShaderConstantProviders)
    //{
    //    ID3D11Buffer* buffer = provider->shaderConstantBuffer();

    //    mDeviceContext->PSSetConstantBuffers(
    //        provider->slot(),
    //        1,
    //        &buffer);
    //}
    ID3D11ShaderResourceView* nullTextures[D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT] = {};
    mDeviceContext->PSSetShaderResources(0, D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT, nullTextures);

    renderSprites(mBaseWindow, renderState);
    flushBuffer(renderState.batchVertices, renderState.NumberOfBatchedVertices, false);

    //MainLog->Log(
    //    "renderer: {}, sprites drawn: {}",
    //    reinterpret_cast<uint64_t>(this),
    //    renderState.SpriteCount);
}

void cSpriteRenderer::flushBuffer(cSpriteVertexData*& batchVertices, int &numberOfBatchedVertices, bool relockBuffer)
{
    if (batchVertices)
    {
        mDeviceContext->Unmap(mVertexBuffer, 0);
        batchVertices = nullptr;
    }

    if (numberOfBatchedVertices)
    {
        mDeviceContext->DrawIndexed(
            numberOfBatchedVertices / 4 * 6, 0, 0);

        numberOfBatchedVertices = 0;
    }

    if (relockBuffer)
    {
        D3D11_MAPPED_SUBRESOURCE mapped = {};
        D3V(mDeviceContext->Map(
            mVertexBuffer,
            0,
            D3D11_MAP_WRITE_DISCARD,
            0,
            &mapped));

        batchVertices =
            static_cast<cSpriteVertexData*>(mapped.pData);
    }
}

void cSpriteRenderer::updateUsedTextures(cPixieWindow& window)
{
    for (auto& sprite : window.mSprites)
    {
        sprite->updateTextures();
    }

    for (auto& subWindow : window.mSubWindows)
        updateUsedTextures(*subWindow);
}

void cSpriteRenderer::releaseEmissionTarget()
{
    if (mEmissionSRV) { mEmissionSRV->Release(); mEmissionSRV = nullptr; }
    if (mEmissionRTV) { mEmissionRTV->Release(); mEmissionRTV = nullptr; }
    if (mEmissionTexture) { mEmissionTexture->Release(); mEmissionTexture = nullptr; }
    mEmissionWidth = 0;
    mEmissionHeight = 0;
}

void cSpriteRenderer::ensureEmissionTarget()
{
    if (mEmissionTexture && mEmissionWidth == mRenderSurfaceWidth &&
        mEmissionHeight == mRenderSurfaceHeight)
        return;

    // Call only when RT1 is unbound. Resource dimensions follow the destination.
    releaseEmissionTarget();
    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = static_cast<UINT>(mRenderSurfaceWidth);
    desc.Height = static_cast<UINT>(mRenderSurfaceHeight);
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    D3V(mDevice->CreateTexture2D(&desc, nullptr, &mEmissionTexture));
    D3V(mDevice->CreateRenderTargetView(mEmissionTexture, nullptr, &mEmissionRTV));
    D3V(mDevice->CreateShaderResourceView(mEmissionTexture, nullptr, &mEmissionSRV));
    mEmissionWidth = mRenderSurfaceWidth;
    mEmissionHeight = mRenderSurfaceHeight;
}

void cSpriteRenderer::UpdateRenderTargetState()
{
    ASSERT(mRenderSurface);
    ASSERT(mRenderSurfaceWidth > 0 && mRenderSurfaceHeight > 0);

    ID3D11ShaderResourceView* nullViews[4] = {};
    mDeviceContext->PSSetShaderResources(0, 4, nullViews);
    // Unbind previous targets before potentially releasing a resized RT1.
    mDeviceContext->OMSetRenderTargets(0, nullptr, nullptr);
    mMRTActive = gUseMRT && mEnableMRT;
    if (mMRTActive)
    {
        // Avoid read/write hazards if postprocessing left RT1 bound as an SRV.
        ID3D11ShaderResourceView* nullEmission = nullptr;
        mDeviceContext->PSSetShaderResources(4, 1, &nullEmission);
        ensureEmissionTarget();
        ID3D11RenderTargetView* targets[] = { mRenderSurface, mEmissionRTV };
        mDeviceContext->OMSetRenderTargets(2, targets, nullptr);
    }
    else
    {
        mDeviceContext->OMSetRenderTargets(1, &mRenderSurface, nullptr);
        // RT1 is genuinely unused when disabled; release its GPU memory.
        if (mEmissionTexture)
            releaseEmissionTarget();
    }

    D3D11_VIEWPORT viewport = {};
    viewport.TopLeftX = 0;
    viewport.TopLeftY = 0;
    viewport.Width = static_cast<float>(mRenderSurfaceWidth);
    viewport.Height = static_cast<float>(mRenderSurfaceHeight);
    viewport.MinDepth = 0.0f;
    viewport.MaxDepth = 1.0f;
    mDeviceContext->RSSetViewports(1, &viewport);

    D3D11_RECT fullRect = { 0, 0, mRenderSurfaceWidth, mRenderSurfaceHeight };
    mDeviceContext->RSSetScissorRects(1, &fullRect);
    mUseClipping = false;

    D3D11_MAPPED_SUBRESOURCE mapped = {};
    D3V(mDeviceContext->Map(mShaderConstants, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped));
    auto constants = static_cast<cShaderConstants *>(mapped.pData);
    constants->TargetSize[0] = static_cast<float>(mRenderSurfaceWidth);
    constants->TargetSize[1] = static_cast<float>(mRenderSurfaceHeight);
    constants->Time = (gFrameTime % 1000) * 0.001f;
    mDeviceContext->Unmap(mShaderConstants, 0);
}

void cSpriteRenderer::Render()
{
    //MainLog->Log(
    //    "render, renderer: {}, RTV: {}, size: {}x{}",
    //    reinterpret_cast<uint64_t>(this),
    //    reinterpret_cast<uint64_t>(mRenderSurface),
    //    mRenderSurfaceWidth,
    //    mRenderSurfaceHeight);

    if (!mIsInitDone)
        Init();

    updateUsedTextures(mBaseWindow);
    UpdateRenderTargetState();

    if (mMRTActive)
    {
        // RT1 must always be cleared, even when RT0 is not.
        const float noEmission[4] = { 0, 0, 0, 0 };
        mDeviceContext->ClearRenderTargetView(mEmissionRTV, noEmission);
    }

    if (mClearBeforeRender)
    {
        const float clearColor[4] = { 0, 0, 0, 0 };
        mDeviceContext->ClearRenderTargetView(mRenderSurface, clearColor);
    }

    mDeviceContext->IASetInputLayout(mDefaultVertexShader->inputLayout());
    mDeviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    mDeviceContext->VSSetShader(mDefaultVertexShader->shader(), nullptr, 0);
    mDeviceContext->VSSetConstantBuffers(0, 1, &mShaderConstants);
    mDeviceContext->PSSetConstantBuffers(0, 1, &mShaderConstants);
    mDeviceContext->PSSetShader(mDefaultPixelShader->shader(), nullptr, 0);
    ID3D11SamplerState* samplers[] =
    {
        mSamplerSates.mAnisotropicWrap,
        mSamplerSates.mLinearWrap,
        mSamplerSates.mLinearClamp,
        mSamplerSates.mPointClamp,
        mSamplerSates.mPointWrap
    };
    mDeviceContext->PSSetSamplers(0, 5, samplers);
    mDeviceContext->RSSetState(mRasterizerState);
    // UpdateBlending() is called for the first sprite in each RenderSprites().

    mBaseWindow.CheckOwnerlessSprites();
    RenderSprites();
}
