#pragma once

class cMouseCursor: public tSingleton<cMouseCursor>
{
	std::unique_ptr<cSprite> mSprite;
	tIntrusivePtr<cTexture> mDefaultCursorTexture;
	bool mIsHidden=false;
	cRegisteredID mMoveListener;
	void OnMouseMove(const cMouseEventData& event);
	cWindowsMessageResult OnSetCursor(WPARAM wParam,LPARAM lParam);
public:
	cMouseCursor();
	~cMouseCursor();
	void setTexture(tIntrusivePtr<cTexture> Texture); // NULL to set it back to default

	void Show();
	void Hide();
};
