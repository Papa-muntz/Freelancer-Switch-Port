#include "dalib_net.h"

// Portable stubs for DirectPlay8 / GameSpy GUN networking on POSIX & Nintendo Switch.
// Full LAN/Switch socket implementation can replace these stubs later.

CDPServer* CDPServer::m_pServer = nullptr;

CDPMsgList::CDPMsgList() = default;
CDPMsgList::~CDPMsgList() = default;
unsigned long CDPClient::m_dwLastMsgReceivedTime = 0;
unsigned long CDPClient::m_dwPingSendTime = 0;
unsigned long CDPClient::m_dwPingReceiveTime = 0;
unsigned long CDPClient::m_dwPingSendCount = 0;
unsigned long CDPClient::m_dwPingReceiveCount = 0;
unsigned long CDPClient::m_dwPingLastTime = 0;
unsigned long CDPClient::m_dwRoundTripTime = 0;
unsigned long CDPClient::m_dwSourcePort = 0;
unsigned long CDPClient::m_dwLinkQuality = 0;
unsigned long CDPServer::m_dwLastMsgReceivedTime = 0;

CDPClient::CDPClient() = default;
CDPClient::~CDPClient() = default;
IDirectPlay8Client* CDPClient::GetClient() { return Client; }
void CDPClient::Cleanup() {}
bool CDPClient::AddConnectAttempt(const wchar_t*, wchar_t*) { return false; }
bool CDPClient::ProcessConnectAttempt() { return false; }
void CDPClient::Close() {}
void CDPClient::CancelEnums() {}
bool CDPClient::Send(unsigned char*, unsigned long) { return false; }
void CDPClient::SetGUID(GUID&) {}
bool CDPClient::EnumerateHosts() { return false; }
bool CDPClient::EnumerateHost(const wchar_t*, unsigned long, unsigned long, unsigned long, unsigned long) { return false; }
void CDPClient::DispatchMsgs(unsigned long) {}
unsigned long CDPClient::GetLastMsgTimestamp() { return m_dwLastMsgReceivedTime; }
unsigned long CDPClient::GetPingDelay() { return m_dwRoundTripTime; }
unsigned long CDPClient::GetSendQueueSize() { return 0; }
bool CDPClient::IsPingOutstanding() { return false; }
void CDPClient::SetSourcePort(unsigned long Port) { m_dwSourcePort = Port; }
unsigned long CDPClient::GetLinkQuality() { return m_dwLinkQuality; }
bool CDPClient::ConnectToServer(const wchar_t*, const wchar_t*) { return false; }
long __stdcall CDPClient::HandleClientMsg(void*, unsigned long, void*) { return 0; }

CDPClientProxy::CDPClientProxy() = default;
CDPClientProxy::~CDPClientProxy() = default;
bool CDPClientProxy::Send(void*, unsigned long) { return false; }
bool CDPClientProxy::SendMsgs() { return false; }
bool CDPClientProxy::Disconnect() { return false; }
bool CDPClientProxy::GetConnectionStats(DPN_CONNECTION_INFO*) { return false; }
double CDPClientProxy::GetLinkSaturation() { return 0.0; }
void CDPClientProxy::OnMsgSent(unsigned long) {}
void CDPClientProxy::UpdateQueueHistory() {}
unsigned int CDPClientProxy::GetSendQSize() { return 0; }
unsigned int CDPClientProxy::GetSendQBytes() { return 0; }

CDPServer::CDPServer() { m_pServer = this; }
CDPServer::~CDPServer() { if (m_pServer == this) m_pServer = nullptr; }
CDPClientProxy* CDPServer::CreateClientProxy() { return new CDPClientProxy(); }
void CDPServer::UpdateDescription() {}
void CDPServer::SetGUID(GUID&) {}
void CDPServer::SetSessionName(const wchar_t*) {}
void CDPServer::SetMaxPlayers(int) {}
void CDPServer::SetPassword(const wchar_t*) {}
void CDPServer::GetHostAddresses() {}
void CDPServer::ReleaseHostAddresses() {}
bool CDPServer::BeginHosting(unsigned int) { return false; }
void CDPServer::StopHosting() {}
void CDPServer::GetPort(std::vector<unsigned long>&) {}
bool CDPServer::SendTo(CDPClientProxy*, void*, unsigned long) { return false; }
void CDPServer::DisconnectClient(unsigned long) {}
bool CDPServer::GetConnectionStats(CDPClientProxy*, DPN_CONNECTION_INFO*) { return false; }
bool CDPServer::GetConnectionStats(DPN_CONNECTION_INFO*) { return false; }
unsigned int CDPServer::GetSendQSize(CDPClientProxy*) { return 0; }
unsigned int CDPServer::GetSendQBytes(CDPClientProxy*) { return 0; }
bool CDPServer::SetEnumResponse(void*, unsigned long) { return false; }
unsigned long CDPServer::GetLastMsgTimestamp() { return m_dwLastMsgReceivedTime; }
void CDPServer::CrashCleanup() {}
void CDPServer::DispatchMsgs() {}
long __stdcall CDPServer::HandleDPServerMsg(void*, unsigned long, void*) { return 0; }

CGunWrapper::CGunWrapper(const char*, GUID&, const char*, unsigned long, wchar_t*) {}
CGunWrapper::~CGunWrapper() = default;
long __stdcall CGunWrapper::Read(Gun2::GUNQueueMessage*) { return 0; }
IGunConnection::ConnectStatus CGunWrapper::GetStatus() { return static_cast<IGunConnection::ConnectStatus>(0); }
void CGunWrapper::Update() {}
void CGunWrapper::Shutdown() {}
