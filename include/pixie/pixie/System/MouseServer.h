#pragma once

struct cMouseEventData
{
	cPoint mPosition;
	bool mShiftState = false;
	bool mCtrlState = false;
	bool mAltState = false;
	double mWheelDelta = 0.0; // in wheel detents
};

class cMouseServer: public tSingleton<cMouseServer>
{
	cRegisteredIDList mListenerIDs;
    cPoint mMousePosition = { -1, -1 };
	void PostEvent(const std::string& endpoint, cPoint position, double wheelDelta = 0.0);
	cWindowsMessageResult OnMouseMove(WPARAM wParam, LPARAM lParam);
	cWindowsMessageResult OnLButtonDown(WPARAM wParam, LPARAM lParam);
	cWindowsMessageResult OnLButtonDoubleClick(WPARAM wParam, LPARAM lParam);
	cWindowsMessageResult OnLButtonUp(WPARAM wParam, LPARAM lParam);
	cWindowsMessageResult OnRButtonDown(WPARAM wParam, LPARAM lParam);
	cWindowsMessageResult OnRButtonUp(WPARAM wParam, LPARAM lParam);
	cWindowsMessageResult OnWheel(WPARAM wParam, LPARAM lParam);
public:
	cMouseServer();
	const cPoint &GetMousePosition() const { return mMousePosition; }
};
