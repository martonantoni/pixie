#include "StdAfx.h"
#include "pixie/pixie/i_pixie.h"
#include "pixie/pixie/2dEngine/sprite_renderer.h"
#include "pixie/pixie/3dEngine/glow_post_processor.h"

cPixieDesktop thePixieDesktop;

extern bool g_IsExitActive;

cPixieDesktop::~cPixieDesktop()
{
	g_IsExitActive = true;
}

void cPixieDesktop::Init(const cInitData &InitData)
{
    setRenderSurface(theDevice->GetBackBufferSurface());
    mGlowPostProcessor = std::make_unique<cGlowPostProcessor>();

	cPixieWindow::Init(InitData);
	SetPlacement(cRect(
		0,
		0,
		theDevice->GetBackBufferWidth(),
		theDevice->GetBackBufferHeight()));
//	cDevice::Get()->AddMainRenderer(mRenderer.get());

	cPixieWindow::cInitData TopLayerInit;
	TopLayerInit.mZOrder=1'000'000;
	TopLayerInit.mPlacement=GetPlacement();
	TopLayerInit.mParentWindow=this;
	TopLayerInit.mFlags=Flag_ClickThrough;
	mTopLayer.Init(TopLayerInit);

	cMouseServer::Get();
	mMouseMessageCenter = theMessageCenter.shared_from_this();
	mMouseEventListeners.push_back(mMouseMessageCenter->listen<cMessageCenter::NoFiltering>("pixie.mouse.move",
		[this](const cMouseEventData& event) { handleMouseEvent(event, &cMouseTarget::OnMouseMove); }));
	mMouseEventListeners.push_back(mMouseMessageCenter->listen<cMessageCenter::NoFiltering>("pixie.mouse.left_button_down",
		[this](const cMouseEventData& event) { handleMouseEvent(event, &cMouseTarget::OnLeftButtonDown); }));
	mMouseEventListeners.push_back(mMouseMessageCenter->listen<cMessageCenter::NoFiltering>("pixie.mouse.left_button_up",
		[this](const cMouseEventData& event) { handleMouseEvent(event, &cMouseTarget::OnLeftButtonUp); }));
	mMouseEventListeners.push_back(mMouseMessageCenter->listen<cMessageCenter::NoFiltering>("pixie.mouse.left_button_double_click",
		[this](const cMouseEventData& event) { handleMouseEvent(event, &cMouseTarget::OnLeftButtonDoubleClick); }));
	mMouseEventListeners.push_back(mMouseMessageCenter->listen<cMessageCenter::NoFiltering>("pixie.mouse.right_button_down",
		[this](const cMouseEventData& event) { handleMouseEvent(event, &cMouseTarget::OnRightButtonDown); }));
	mMouseEventListeners.push_back(mMouseMessageCenter->listen<cMessageCenter::NoFiltering>("pixie.mouse.right_button_up",
		[this](const cMouseEventData& event) { handleMouseEvent(event, &cMouseTarget::OnRightButtonUp); }));
	mMouseEventListeners.push_back(mMouseMessageCenter->listen<cMessageCenter::NoFiltering>("pixie.mouse.wheel",
		[this](const cMouseEventData& event) { handleMouseWheel(event); }));
}

void cPixieDesktop::handleMouseEvent(const cMouseEventData& event, void (cMouseTarget::*MouseEventHandlerFunction)(cPoint Point, bool IsInside))
{
	mMouseEventShiftState = event.mShiftState;
	mMouseEventCtrlState = event.mCtrlState;
	mMouseEventAltState = event.mAltState;
	cPoint screenCoordinates = event.mPosition;
	auto TargetResult=GetMouseTargetAt(screenCoordinates);
	cMouseTarget *IgnoredTarget=nullptr;
	if(MouseEventHandlerFunction==&cMouseTarget::OnMouseMove)
	{
		if(mLastMoveTarget!=TargetResult.mResult)
		{
			if(mLastMoveTarget)
			{
				mLastMoveTarget->OnMouseMove(screenCoordinates, false);
				IgnoredTarget=mLastMoveTarget;
			}
			mLastMoveTarget=TargetResult.mResult;
		}
	}
	mMouseTrackers.ForEach([&](auto MouseTarget)
	{
		if(TargetResult.mResult!=MouseTarget&&(!IgnoredTarget||TargetResult.mResult!=IgnoredTarget))
			(MouseTarget->*MouseEventHandlerFunction)(screenCoordinates,false);
	});
	if(TargetResult.mResult)
		(TargetResult.mResult->*MouseEventHandlerFunction)(screenCoordinates,true);
}

void cPixieDesktop::handleMouseWheel(const cMouseEventData& event)
{
	mMouseEventShiftState = event.mShiftState;
	mMouseEventCtrlState = event.mCtrlState;
	mMouseEventAltState = event.mAltState;
	auto TargetResult = GetMouseTargetAt(event.mPosition);
	if (TargetResult.mResult)
		TargetResult.mResult->OnMouseWheel(event.mPosition, event.mWheelDelta, true);
}

void cPixieDesktop::MouseTargetRemoved(cMouseTarget *MouseTarget)
{
	if(mLastMoveTarget==MouseTarget)
		mLastMoveTarget=nullptr;
}

cRegisteredID cPixieDesktop::RegisterMouseTracker(cMouseTarget *MouseTarget)
{
	return mMouseTrackers.Register(MouseTarget);
}

bool cPixieDesktop::IsReachable(const cPixieWindow *Window) const
{
	switch(CheckModality(Window))
	{
	case cPixieWindow::eModalityCheckResult::Blocked:
		return false;
	case cPixieWindow::eModalityCheckResult::Reached:
		return true;
	case cPixieWindow::eModalityCheckResult::NotFound:
		return Window==this;
	}
	return false;
}

void cPixieDesktop::render()
{
    if (!gUseMRT)
    {
        spriteRenderer().setMRTEnabled(false);
        setRenderSurface(theDevice->GetBackBufferSurface());
        if (mGlowPostProcessor)
            mGlowPostProcessor->releaseTargets();
        spriteRenderer().SetClearBeforeRender(false);
        cRootWindow::render();
        return;
    }

    if (!mGlowPostProcessor)
        mGlowPostProcessor = std::make_unique<cGlowPostProcessor>();

    const int width = theDevice->GetBackBufferWidth();
    const int height = theDevice->GetBackBufferHeight();
    mGlowPostProcessor->ensureTargets(width, height);
    setRenderSurface(mGlowPostProcessor->colorRenderTarget());
    spriteRenderer().setMRTEnabled(true);
    // The desktop has no previously rendered contents to preserve in RT0.
    spriteRenderer().SetClearBeforeRender(true);
    cRootWindow::render();
    mGlowPostProcessor->present(
        mGlowPostProcessor->colorShaderResourceView(),
        spriteRenderer().emissionShaderResourceView(),
        theDevice->GetBackBufferSurface(), mDisplayMode, width, height);
}
