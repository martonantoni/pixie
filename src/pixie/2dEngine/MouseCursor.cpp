#include "StdAfx.h"
#include "pixie/pixie/i_pixie.h"
cMouseCursor::cMouseCursor()
	: mMoveListener(theMessageCenter.listen<cMessageCenter::NoFiltering>("pixie.mouse.move",
		[this](const cMouseEventData& event) { OnMouseMove(event); }))
{
	mDefaultCursorTexture=theTextureManager.getTexture("cursor_arrow");
	mSprite=std::make_unique<cSprite>();
	mSprite->SetWindow(&thePixieDesktop.GetTopLayer());
	mSprite->setTexture(mDefaultCursorTexture);
	mSprite->SetPosition(20,20);
	mSprite->SetSize(32,32);
	mSprite->SetZOrder(1000);
	mSprite->Show();
	theIDSink=cPrimaryWindow::Get().AddMessageHandler(WM_SETCURSOR, [this](auto wp, auto lp) { return OnSetCursor(wp, lp); });
}

cMouseCursor::~cMouseCursor()
{
}

void cMouseCursor::OnMouseMove(const cMouseEventData& event)
{
	mSprite->SetPosition(event.mPosition);
}

cWindowsMessageResult cMouseCursor::OnSetCursor(WPARAM wParam,LPARAM lParam)
{
	static BOOL IsVisible=true;
	if(LOWORD(lParam)==HTCLIENT)
	{
		if(IsVisible)
		{
			ShowCursor(false);
			IsVisible=false;
			if(!mIsHidden)
				mSprite->Show();
		}
	}
	else
	{
		if(!IsVisible)
		{
			ShowCursor(true);
			IsVisible=true;
			mSprite->Hide();
		}
	}
	return cWindowsMessageResult(FALSE);
}

void cMouseCursor::setTexture(tIntrusivePtr<cTexture> Texture)
{
	if(Texture)
		mSprite->setTexture(Texture);
	else
		mSprite->setTexture(mDefaultCursorTexture);
}

void cMouseCursor::Show()
{
	mIsHidden=false;
	mSprite->Show();
}

void cMouseCursor::Hide()
{
	mIsHidden=true;
	mSprite->Hide();
}
