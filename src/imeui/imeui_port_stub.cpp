#include "imeui.h"

#include <cstring>

// Portable stub for IMEUI on POSIX / Nintendo Switch.

static IMEFocus* g_imeFocusSingleton = nullptr;
static _IMEUI_APPEARANCE g_defaultAppearance{};

CCaret::CCaret(HWND) : m_bShow(false), BlinkTimestamp(0), m_bCaretState(false), m_nX(0), m_nY(0), m_bBlink(false) {}
CCaret::~CCaret() = default;
CCaret& CCaret::operator=(const CCaret& other) = default;
void CCaret::Show(bool bShow) { m_bShow = bShow; }
bool CCaret::SetPos(int x, int y) { m_nX = x; m_nY = y; return true; }
bool CCaret::UpdateCaret() { return false; }
void CCaret::SetBlink(bool bBlink) { m_bBlink = bBlink; }

CInputBox::CInputBox()
    : m_Caret(nullptr), m_rcBounding{}, m_nCaretPosX(0), m_nCaretPosY(0),
      m_Title{}, m_dwMarginX(0), m_dwMarginY(0), m_bHasFocus(false),
      m_dwBufferSize(0), m_pBuffer(nullptr), m_dwCaretPos(0), m_bInsertMode(true) {}
CInputBox::CInputBox(const CInputBox& other) = default;
CInputBox::~CInputBox() { delete[] m_pBuffer; m_pBuffer = nullptr; }
CInputBox& CInputBox::operator=(const CInputBox& other) = default;
void CInputBox::OnSetFocus() { m_bHasFocus = true; }
void CInputBox::OnKillFocus() { m_bHasFocus = false; }
void CInputBox::Resize(const RECT* pRect) { if (pRect) m_rcBounding = *pRect; }
bool CInputBox::HandleKey(UINT) { return false; }
bool CInputBox::CharFilter(unsigned short ch) const { return ch >= 32; }
void CInputBox::UpdatedText(const unsigned short*) {}
CCaret* CInputBox::GetCaret() { return &m_Caret; }
const RECT* CInputBox::GetRect() { return &m_rcBounding; }
DWORD CInputBox::GetMarginX() const { return m_dwMarginX; }
DWORD CInputBox::GetMarginY() const { return m_dwMarginY; }
unsigned short* CInputBox::GetTitle() { return m_Title; }
void CInputBox::SetTitle(unsigned short* pTitle) {
    if (pTitle) {
        size_t i = 0;
        while (i < 31 && pTitle[i]) { m_Title[i] = pTitle[i]; ++i; }
        m_Title[i] = 0;
    }
}
void CInputBox::SetMargins(DWORD x, DWORD y) { m_dwMarginX = x; m_dwMarginY = y; }
void CInputBox::SetInputBufferSize(DWORD dwSize) {
    if (dwSize == m_dwBufferSize) return;
    delete[] m_pBuffer;
    m_dwBufferSize = dwSize;
    m_pBuffer = dwSize ? new unsigned short[dwSize]{} : nullptr;
    m_dwCaretPos = 0;
}
bool CInputBox::HandleWideChar(unsigned short ch) {
    if (!m_pBuffer || m_dwCaretPos + 1 >= m_dwBufferSize) return false;
    m_pBuffer[m_dwCaretPos++] = ch;
    m_pBuffer[m_dwCaretPos] = 0;
    return true;
}
bool CInputBox::HandleMultiByteChar(char ch) {
    return HandleWideChar(static_cast<unsigned char>(ch));
}
void CInputBox::ToggleInsertMode() { m_bInsertMode = !m_bInsertMode; }
bool CInputBox::MoveCaret(bool, bool) { return false; }
void CInputBox::RecalcCaretPos() {}
void CInputBox::AddChar(unsigned short ch) { HandleWideChar(ch); }
bool CInputBox::DeleteChar() { return false; }
void CInputBox::ResetCaret() { m_dwCaretPos = 0; }
bool CInputBox::MoveCaretLeft(bool) { return false; }
bool CInputBox::MoveCaretRight(bool) { return false; }
bool CInputBox::MoveCaretHead() { m_dwCaretPos = 0; return true; }
bool CInputBox::MoveCaretTail() { return true; }
int CInputBox::GetFreeInputBufferSize() const { return static_cast<int>(m_dwBufferSize - m_dwCaretPos); }

IMEInputBox::IMEInputBox(const LOGFONTA*) : m_pFont(nullptr) {}
IMEInputBox::IMEInputBox(const IMEInputBox& other) = default;
IMEInputBox::~IMEInputBox() = default;
IMEInputBox& IMEInputBox::operator=(const IMEInputBox& other) = default;
void IMEInputBox::OnSetFocus() { CInputBox::OnSetFocus(); }
void IMEInputBox::OnKillFocus() { CInputBox::OnKillFocus(); }
void IMEInputBox::Resize(const RECT* pRect) { CInputBox::Resize(pRect); }
HFONT IMEInputBox::GetHFont() { return nullptr; }
const LOGFONTA* IMEInputBox::GetFont() { return nullptr; }
bool IMEInputBox::IsImeOn() const { return false; }
void IMEInputBox::SetFont(LOGFONTA*) {}
void IMEInputBox::ImeShowToolbar(bool) {}
void IMEInputBox::ToggleInsertMode() { CInputBox::ToggleInsertMode(); }
bool IMEInputBox::CalcCaretPos(POINT*) { return false; }
void IMEInputBox::UpdateAppearance() {}

IMEFocus::IMEFocus(HWND)
    : Field04(0), m_ListHead(nullptr), m_NumBoxes(0), m_pActiveInputBox(nullptr),
      m_bFlag14(false), m_bRevertLevel3Drawing(false), m_bUiInitOk(false), m_bImeAvailable(false)
{
    g_imeFocusSingleton = this;
}
IMEFocus::IMEFocus(const IMEFocus& other) = default;
IMEFocus::~IMEFocus() noexcept(false) {
    if (g_imeFocusSingleton == this) g_imeFocusSingleton = nullptr;
}
IMEFocus& IMEFocus::operator=(const IMEFocus& other) = default;
void IMEFocus::OnSize(HWND, UINT, LPARAM) {}
void IMEFocus::OnSetFocus() {}
void IMEFocus::OnKillFocus() {}
bool IMEFocus::OnLButtonDown(HWND, UINT, LPARAM) { return false; }
bool IMEFocus::OnLButtonUp(HWND, UINT, LPARAM) { return false; }
bool IMEFocus::OnMouseMove(HWND, UINT, LPARAM) { return false; }
bool IMEFocus::OnChar(UINT) { return false; }
bool IMEFocus::OnKeyDown(UINT) { return false; }
void IMEFocus::SetFocus(IMEInputBox* pInputBox, bool) { m_pActiveInputBox = pInputBox; }
void IMEFocus::Draw(void*) {}
const _IMEUI_APPEARANCE* IMEFocus::GetDefaultAppearance() { return &g_defaultAppearance; }
IMEInputBox* IMEFocus::GetFocus() const { return m_pActiveInputBox; }
IMEInputBox* IMEFocus::GetInputBox(int) const { return nullptr; }
CImeUiFont_Base* IMEFocus::GetSymbolFont() { return nullptr; }
bool IMEFocus::HasRevertedLevel3Drawing() const { return m_bRevertLevel3Drawing; }
bool IMEFocus::IgnoreHotKey(const MSG*) const { return false; }
bool IMEFocus::IsImeAvailable() const { return false; }
int IMEFocus::NumInputBoxes() const { return m_NumBoxes; }
IMEInputBox* IMEFocus::RegisterInputBox(IMEInputBox* pInputBox) { return pInputBox; }
IMEInputBox* IMEFocus::RemoveInputBox(int) { return nullptr; }
IMEInputBox* IMEFocus::RemoveInputBox(IMEInputBox*) { return nullptr; }
void IMEFocus::RevertLevel3Drawing(bool bRevert) { m_bRevertLevel3Drawing = bRevert; }
void IMEFocus::SetSupportLevel(int) {}
bool IMEFocus::WndProc(HWND, UINT, WPARAM, LPARAM, int* pHandled) {
    if (pHandled) *pHandled = 0;
    return false;
}
IMEFocus* IMEFocus::GetSingleton() { return g_imeFocusSingleton; }
