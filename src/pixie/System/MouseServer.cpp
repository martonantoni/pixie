#include "StdAfx.h"
#include "pixie/pixie/i_pixie.h"

#include <windowsx.h>

cMouseServer::cMouseServer()
{
	cPrimaryWindow &PrimaryWindow=cPrimaryWindow::Get();
	mListenerIDs.push_back(PrimaryWindow.AddMessageHandler(WM_MOUSEMOVE, [this](auto wp, auto lp) { return OnMouseMove(wp, lp); }));
	mListenerIDs.push_back(PrimaryWindow.AddMessageHandler(WM_LBUTTONDOWN, [this](auto wp, auto lp) {return OnLButtonDown(wp, lp); }));
	mListenerIDs.push_back(PrimaryWindow.AddMessageHandler(WM_LBUTTONDBLCLK, [this](auto wp, auto lp) {return OnLButtonDoubleClick(wp, lp); }));
	mListenerIDs.push_back(PrimaryWindow.AddMessageHandler(WM_LBUTTONUP, [this](auto wp, auto lp) {return OnLButtonUp(wp, lp); }));
	mListenerIDs.push_back(PrimaryWindow.AddMessageHandler(WM_RBUTTONDOWN, [this](auto wp, auto lp) {return OnRButtonDown(wp, lp); }));
	mListenerIDs.push_back(PrimaryWindow.AddMessageHandler(WM_RBUTTONUP, [this](auto wp, auto lp) {return OnRButtonUp(wp, lp); }));
	mListenerIDs.push_back(PrimaryWindow.AddMessageHandler(WM_MOUSEWHEEL, [this](auto wp, auto lp) {return OnWheel(wp, lp); }));
}

void cMouseServer::PostEvent(const std::string& endpoint, cPoint position, double wheelDelta)
{
	theMessageCenter.post(endpoint, cMouseEventData{
		.mPosition = position,
		.mShiftState = (GetKeyState(VK_SHIFT) & 0x8000) != 0,
		.mCtrlState = (GetKeyState(VK_CONTROL) & 0x8000) != 0,
		.mAltState = (GetKeyState(VK_MENU) & 0x8000) != 0,
		.mWheelDelta = wheelDelta
	});
}

cWindowsMessageResult cMouseServer::OnMouseMove(WPARAM wParam, LPARAM lParam)
{
	mMousePosition = cPoint(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
	PostEvent("pixie.mouse.move", mMousePosition);
	return cWindowsMessageResult();
}

cWindowsMessageResult cMouseServer::OnLButtonDown(WPARAM wParam, LPARAM lParam)
{
	::SetCapture(cPrimaryWindow::Get().mWindowHandle);
	mMousePosition = cPoint(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
	PostEvent("pixie.mouse.left_button_down", mMousePosition);
	return cWindowsMessageResult();
}

cWindowsMessageResult cMouseServer::OnLButtonUp(WPARAM wParam, LPARAM lParam)
{
	::ReleaseCapture();
	mMousePosition = cPoint(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
	PostEvent("pixie.mouse.left_button_up", mMousePosition);
	return cWindowsMessageResult();
}

cWindowsMessageResult cMouseServer::OnLButtonDoubleClick(WPARAM wParam, LPARAM lParam)
{
	mMousePosition = cPoint(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
	PostEvent("pixie.mouse.left_button_double_click", mMousePosition);
	return cWindowsMessageResult();
}

cWindowsMessageResult cMouseServer::OnRButtonDown(WPARAM wParam, LPARAM lParam)
{
	mMousePosition = cPoint(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
	PostEvent("pixie.mouse.right_button_down", mMousePosition);
	return cWindowsMessageResult();
}

cWindowsMessageResult cMouseServer::OnRButtonUp(WPARAM wParam, LPARAM lParam)
{
	mMousePosition = cPoint(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
	PostEvent("pixie.mouse.right_button_up", mMousePosition);
	return cWindowsMessageResult();
}

cWindowsMessageResult cMouseServer::OnWheel(WPARAM wParam, LPARAM lParam)
{
	// adjust coordinates to be relative to the window
	POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
	ScreenToClient(cPrimaryWindow::Get().mWindowHandle, &pt);
	PostEvent("pixie.mouse.wheel", cPoint(pt.x, pt.y), GET_WHEEL_DELTA_WPARAM(wParam) / double(WHEEL_DELTA));
	return cWindowsMessageResult();
}
