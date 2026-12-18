/*
steam-broker.c - Windows implementation of the Xash3D FWGS Steam API broker
Protocol: https://github.com/FWGS/xash3d-fwgs/blob/master/Documentation/extensions/steam-broker.md

Behaviour follows FWGS/steam-broker (Rust, Linux only):
  - listens on 127.0.0.1:27420 (or argv[1]),
  - sb_gamedir initializes Steamworks with the matching AppID (cstrike -> 10),
  - sb_connect returns a genuine ticket from ISteamUser::InitiateGameConnection,
  - sb_disconnect / sb_terminate end the game connection.
Steamworks can't be re-initialized in one process, so the process exits after a
game session; a parent "supervisor" process relaunches it (no console window,
output goes to steam-broker.log next to the executable).

steam_api64.dll (Steamworks SDK redistributable) must sit next to the exe.
The Steam client must be running and logged in with an account owning the game.
*/
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include <tlhelp32.h>
#include <mmsystem.h>
#include <mstcpip.h>
#include "ranked_sig.h"

#define FRAME_HEADER     "SBRK"
#define MAX_PAYLOAD      4096
#define RESPONSE_HEADER  "sb_connect\n"
#define DEFAULT_LISTEN   "127.0.0.1:27420"
#define EXIT_BIND_FAILED 2
#define EXIT_RESTART     0
#define CHILD_ENV        "STEAM_BROKER_CHILD"

/* Steamworks flat API (resolved at runtime from steam_api64.dll) */
typedef int      (__cdecl *pfnInitFlat_t)( char *errMsg );
typedef void     (__cdecl *pfnVoid_t)( void );
typedef void    *(__cdecl *pfnSteamUser_t)( void );
typedef uint64_t (__cdecl *pfnGetSteamID_t)( void *self );
typedef int      (__cdecl *pfnInitiate_t)( void *self, void *blob, int maxBlob, uint64_t serverId, uint32_t ip, uint16_t port, int secure );
typedef void     (__cdecl *pfnTerminate_t)( void *self, uint32_t ip, uint16_t port );

static struct
{
	HMODULE dll;
	pfnInitFlat_t InitFlat;
	pfnVoid_t RunCallbacks, Shutdown;
	pfnSteamUser_t SteamUser;
	pfnGetSteamID_t GetSteamID;
	pfnInitiate_t Initiate;
	pfnTerminate_t Terminate;
	void *user;
	int app_id; /* 0 = not initialized */

	/* matchmaking (cstest extension) */
	void *mm, *utils, *netutils, *friends;
	uint64_t (__cdecl *RequestLobbyList)( void * );
	void     (__cdecl *AddStringFilter)( void *, const char *, const char *, int );
	void     (__cdecl *AddSlotsFilter)( void *, int );
	void     (__cdecl *AddDistanceFilter)( void *, int );
	uint64_t (__cdecl *GetLobbyByIndex)( void *, int );
	uint64_t (__cdecl *CreateLobby)( void *, int, int );
	uint64_t (__cdecl *JoinLobby)( void *, uint64_t );
	void     (__cdecl *LeaveLobby)( void *, uint64_t );
	int      (__cdecl *GetNumLobbyMembers)( void *, uint64_t );
	uint64_t (__cdecl *GetLobbyMemberByIndex)( void *, uint64_t, int );
	const char *(__cdecl *GetLobbyData)( void *, uint64_t, const char * );
	int      (__cdecl *SetLobbyData)( void *, uint64_t, const char *, const char * );
	const char *(__cdecl *GetLobbyMemberData)( void *, uint64_t, uint64_t, const char * );
	void     (__cdecl *SetLobbyMemberData)( void *, uint64_t, const char *, const char * );
	uint64_t (__cdecl *GetLobbyOwner)( void *, uint64_t );
	int      (__cdecl *SetLobbyJoinable)( void *, uint64_t, int );
	int      (__cdecl *IsAPICallCompleted)( void *, uint64_t, uint8_t * );
	int      (__cdecl *GetAPICallResult)( void *, uint64_t, void *, int, int, uint8_t * );
	void     (__cdecl *InitRelayNetworkAccess)( void * );
	float    (__cdecl *GetLocalPingLocation)( void *, void * );
	int      (__cdecl *EstimatePing)( void *, const void *, const void * );
	void     (__cdecl *PingLocationToString)( void *, const void *, char *, int );
	int      (__cdecl *ParsePingLocation)( void *, const char *, void * );
	const char *(__cdecl *GetFriendPersonaName)( void *, uint64_t );

	/* relay (SteamNetworkingMessages over Steam Datagram Relay) */
	void *msgs;
	int      (__cdecl *SendMessageToUser)( void *, const void *ident, const void *, uint32_t, int, int );
	int      (__cdecl *ReceiveMessages)( void *, int, void **, int );
	int      (__cdecl *AcceptSession)( void *, const void *ident );
	int      (__cdecl *CloseSession)( void *, const void *ident );
	void     (__cdecl *MessageRelease)( void * );
	void     (__cdecl *IdentClear)( void * );
	void     (__cdecl *IdentSetSteamID64)( void *, uint64_t );
	uint64_t (__cdecl *IdentGetSteamID64)( void * );
	int      (__cdecl *SetGlobalSessionRequest)( void *, void (__cdecl *)( void * ));
	int      (__cdecl *SetGlobalSessionFailed)( void *, void (__cdecl *)( void * ));
	void     (__cdecl *SetDebugOutput)( void *, int, void (__cdecl *)( int, const char * ));

	/* party (friends) */
	int      (__cdecl *GetFriendCount)( void *, int );
	uint64_t (__cdecl *GetFriendByIndex)( void *, int, int );
	int      (__cdecl *GetFriendPersonaState)( void *, uint64_t );
	int      (__cdecl *SetRichPresence)( void *, const char *, const char * );
	const char *(__cdecl *GetFriendRichPresence)( void *, uint64_t, const char * );
	int      (__cdecl *DeleteLobbyData)( void *, uint64_t, const char * );
	void     (__cdecl *RequestFriendRichPresence)( void *, uint64_t );
	unsigned char (__cdecl *GetFriendGamePlayed)( void *, uint64_t, void * ); /* CS:OPS: friends list of the menu */

	/* favorite servers (server browser import) */
	int      (__cdecl *GetFavoriteGameCount)( void * );
	unsigned char (__cdecl *GetFavoriteGame)( void *, int, uint32_t *, uint32_t *, uint16_t *, uint16_t *, uint32_t *, uint32_t * );

	/* avatars (scoreboard) */
	unsigned char (__cdecl *RequestUserInformation)( void *, uint64_t, unsigned char );
	int      (__cdecl *GetMediumFriendAvatar)( void *, uint64_t );
	unsigned char (__cdecl *GetImageSize)( void *, int, uint32_t *, uint32_t * );
	unsigned char (__cdecl *GetImageRGBA)( void *, int, uint8_t *, int );

	/* server browser: the Steam list of game servers (ISteamMatchmakingServers) */
	void *servers;
	void    *(__cdecl *RequestInternetServerList)( void *, uint32_t, void **, uint32_t, void * );
	void    *(__cdecl *GetServerDetails)( void *, void *, int );
	int      (__cdecl *GetServerCount)( void *, void * );
	int      (__cdecl *IsRefreshing)( void *, void * );
	void     (__cdecl *ReleaseRequest)( void *, void * );
	void     (__cdecl *CancelQuery)( void *, void * );
} steam;

static uint32_t fastrand32( void )
{
	static uint32_t x;
	if( !x ) x = GetTickCount( ) ^ ( GetCurrentProcessId( ) << 16 ) ^ 0x9E3779B9U;
	x ^= x << 13; x ^= x >> 17; x ^= x << 5;
	return x;
}

static FILE *logout;
static int is_mm_helper;

static void Log( const char *fmt, ... )
{
	SYSTEMTIME t;
	va_list ap;
	FILE *f = logout ? logout : stdout;
	GetLocalTime( &t );
	fprintf( f, "[%02d:%02d:%02d] %s", t.wHour, t.wMinute, t.wSecond, is_mm_helper ? "(mm) " : "" );
	va_start( ap, fmt );
	vfprintf( f, fmt, ap );
	va_end( ap );
	fputc( '\n', f );
	fflush( f );
}

static int AppIdForGamedir( const char *g )
{
	static const struct { const char *dir; int id; } t[] = {
		{ "cstrike", 10 }, { "tfc", 20 }, { "dod", 30 }, { "dmc", 40 },
		{ "gearbox", 50 }, { "ricochet", 60 }, { "valve", 70 }, { "czero", 80 },
		{ "czeror", 100 }, { "bshift", 130 }, { "cstrike_beta", 150 },
	};
	for( size_t i = 0; i < sizeof( t ) / sizeof( t[0] ); i++ )
		if( !_stricmp( g, t[i].dir ))
			return t[i].id;
	Log( "warning: unknown gamedir \"%s\", falling back to AppID 70", g );
	return 70;
}

static int SteamInit( int app_id )
{
	char err[1024] = "";
	char num[16];
	char exe[MAX_PATH], dir[MAX_PATH], *slash;

	GetModuleFileNameA( NULL, exe, sizeof( exe ));
	strcpy( dir, exe );
	if(( slash = strrchr( dir, '\\' ))) *slash = 0;

	{
		char forced[16];
		if( GetEnvironmentVariableA( "STEAM_BROKER_FORCE_APPID", forced, sizeof( forced )) && atoi( forced ) > 0 )
		{
			Log( "test: forcing AppID %s instead of %d", forced, app_id );
			app_id = atoi( forced );
		}
	}

	/* Steamworks reads the AppID from steam_appid.txt in the cwd, or from the
	   SteamAppId environment variable. Use a private temp dir for the file. */
	snprintf( num, sizeof( num ), "%d", app_id );
	SetEnvironmentVariableA( "SteamAppId", num );
	SetEnvironmentVariableA( "SteamGameId", num );
	{
		char tmp[MAX_PATH], path[MAX_PATH];
		GetTempPathA( sizeof( tmp ), tmp );
		snprintf( path, sizeof( path ), "%ssteam-broker-%lu", tmp, GetCurrentProcessId( ));
		CreateDirectoryA( path, NULL );
		SetCurrentDirectoryA( path );
		FILE *f = fopen( "steam_appid.txt", "w" );
		if( f ) { fputs( num, f ); fclose( f ); }
	}

	if( !steam.dll )
	{
		char dllpath[MAX_PATH];
		snprintf( dllpath, sizeof( dllpath ), "%s\\steam_api64.dll", dir );
		steam.dll = LoadLibraryA( dllpath );
		if( !steam.dll )
		{
			Log( "error: can't load %s (error %lu)", dllpath, GetLastError( ));
			return 0;
		}
		steam.InitFlat     = (pfnInitFlat_t)GetProcAddress( steam.dll, "SteamAPI_InitFlat" );
		steam.RunCallbacks = (pfnVoid_t)GetProcAddress( steam.dll, "SteamAPI_RunCallbacks" );
		steam.Shutdown     = (pfnVoid_t)GetProcAddress( steam.dll, "SteamAPI_Shutdown" );
		steam.SteamUser    = (pfnSteamUser_t)GetProcAddress( steam.dll, "SteamAPI_SteamUser_v023" );
		steam.GetSteamID   = (pfnGetSteamID_t)GetProcAddress( steam.dll, "SteamAPI_ISteamUser_GetSteamID" );
		steam.Initiate     = (pfnInitiate_t)GetProcAddress( steam.dll, "SteamAPI_ISteamUser_InitiateGameConnection_DEPRECATED" );
		steam.Terminate    = (pfnTerminate_t)GetProcAddress( steam.dll, "SteamAPI_ISteamUser_TerminateGameConnection_DEPRECATED" );
		if( !steam.InitFlat || !steam.RunCallbacks || !steam.Shutdown || !steam.SteamUser
			|| !steam.GetSteamID || !steam.Initiate || !steam.Terminate )
		{
			Log( "error: steam_api64.dll is missing required exports" );
			return 0;
		}
#define MM_SYM( field, name ) steam.field = (__typeof__( steam.field ))(void *)GetProcAddress( steam.dll, name )
		MM_SYM( RequestLobbyList, "SteamAPI_ISteamMatchmaking_RequestLobbyList" );
		MM_SYM( AddStringFilter, "SteamAPI_ISteamMatchmaking_AddRequestLobbyListStringFilter" );
		MM_SYM( AddSlotsFilter, "SteamAPI_ISteamMatchmaking_AddRequestLobbyListFilterSlotsAvailable" );
		MM_SYM( AddDistanceFilter, "SteamAPI_ISteamMatchmaking_AddRequestLobbyListDistanceFilter" );
		MM_SYM( GetLobbyByIndex, "SteamAPI_ISteamMatchmaking_GetLobbyByIndex" );
		MM_SYM( CreateLobby, "SteamAPI_ISteamMatchmaking_CreateLobby" );
		MM_SYM( JoinLobby, "SteamAPI_ISteamMatchmaking_JoinLobby" );
		MM_SYM( LeaveLobby, "SteamAPI_ISteamMatchmaking_LeaveLobby" );
		MM_SYM( GetNumLobbyMembers, "SteamAPI_ISteamMatchmaking_GetNumLobbyMembers" );
		MM_SYM( GetLobbyMemberByIndex, "SteamAPI_ISteamMatchmaking_GetLobbyMemberByIndex" );
		MM_SYM( GetLobbyData, "SteamAPI_ISteamMatchmaking_GetLobbyData" );
		MM_SYM( SetLobbyData, "SteamAPI_ISteamMatchmaking_SetLobbyData" );
		MM_SYM( GetLobbyMemberData, "SteamAPI_ISteamMatchmaking_GetLobbyMemberData" );
		MM_SYM( SetLobbyMemberData, "SteamAPI_ISteamMatchmaking_SetLobbyMemberData" );
		MM_SYM( GetLobbyOwner, "SteamAPI_ISteamMatchmaking_GetLobbyOwner" );
		MM_SYM( SetLobbyJoinable, "SteamAPI_ISteamMatchmaking_SetLobbyJoinable" );
		MM_SYM( IsAPICallCompleted, "SteamAPI_ISteamUtils_IsAPICallCompleted" );
		MM_SYM( GetAPICallResult, "SteamAPI_ISteamUtils_GetAPICallResult" );
		MM_SYM( InitRelayNetworkAccess, "SteamAPI_ISteamNetworkingUtils_InitRelayNetworkAccess" );
		MM_SYM( GetLocalPingLocation, "SteamAPI_ISteamNetworkingUtils_GetLocalPingLocation" );
		MM_SYM( EstimatePing, "SteamAPI_ISteamNetworkingUtils_EstimatePingTimeBetweenTwoLocations" );
		MM_SYM( PingLocationToString, "SteamAPI_ISteamNetworkingUtils_ConvertPingLocationToString" );
		MM_SYM( ParsePingLocation, "SteamAPI_ISteamNetworkingUtils_ParsePingLocationString" );
		MM_SYM( GetFriendPersonaName, "SteamAPI_ISteamFriends_GetFriendPersonaName" );
		MM_SYM( SendMessageToUser, "SteamAPI_ISteamNetworkingMessages_SendMessageToUser" );
		MM_SYM( ReceiveMessages, "SteamAPI_ISteamNetworkingMessages_ReceiveMessagesOnChannel" );
		MM_SYM( AcceptSession, "SteamAPI_ISteamNetworkingMessages_AcceptSessionWithUser" );
		MM_SYM( CloseSession, "SteamAPI_ISteamNetworkingMessages_CloseSessionWithUser" );
		MM_SYM( MessageRelease, "SteamAPI_SteamNetworkingMessage_t_Release" );
		MM_SYM( IdentClear, "SteamAPI_SteamNetworkingIdentity_Clear" );
		MM_SYM( IdentSetSteamID64, "SteamAPI_SteamNetworkingIdentity_SetSteamID64" );
		MM_SYM( IdentGetSteamID64, "SteamAPI_SteamNetworkingIdentity_GetSteamID64" );
		MM_SYM( SetGlobalSessionRequest, "SteamAPI_ISteamNetworkingUtils_SetGlobalCallback_MessagesSessionRequest" );
		MM_SYM( SetGlobalSessionFailed, "SteamAPI_ISteamNetworkingUtils_SetGlobalCallback_MessagesSessionFailed" );
		MM_SYM( SetDebugOutput, "SteamAPI_ISteamNetworkingUtils_SetDebugOutputFunction" );
		MM_SYM( GetFriendCount, "SteamAPI_ISteamFriends_GetFriendCount" );
		MM_SYM( GetFriendByIndex, "SteamAPI_ISteamFriends_GetFriendByIndex" );
		MM_SYM( GetFriendPersonaState, "SteamAPI_ISteamFriends_GetFriendPersonaState" );
		MM_SYM( SetRichPresence, "SteamAPI_ISteamFriends_SetRichPresence" );
		MM_SYM( GetFriendRichPresence, "SteamAPI_ISteamFriends_GetFriendRichPresence" );
		MM_SYM( DeleteLobbyData, "SteamAPI_ISteamMatchmaking_DeleteLobbyData" );
		MM_SYM( RequestFriendRichPresence, "SteamAPI_ISteamFriends_RequestFriendRichPresence" );
		MM_SYM( GetFriendGamePlayed, "SteamAPI_ISteamFriends_GetFriendGamePlayed" );
		MM_SYM( GetFavoriteGameCount, "SteamAPI_ISteamMatchmaking_GetFavoriteGameCount" );
		MM_SYM( GetFavoriteGame, "SteamAPI_ISteamMatchmaking_GetFavoriteGame" );
		MM_SYM( RequestUserInformation, "SteamAPI_ISteamFriends_RequestUserInformation" );
		MM_SYM( GetMediumFriendAvatar, "SteamAPI_ISteamFriends_GetMediumFriendAvatar" );
		MM_SYM( GetImageSize, "SteamAPI_ISteamUtils_GetImageSize" );
		MM_SYM( GetImageRGBA, "SteamAPI_ISteamUtils_GetImageRGBA" );
		steam.RequestInternetServerList = (void *)GetProcAddress( steam.dll, "SteamAPI_ISteamMatchmakingServers_RequestInternetServerList" );
		steam.GetServerDetails = (void *)GetProcAddress( steam.dll, "SteamAPI_ISteamMatchmakingServers_GetServerDetails" );
		steam.GetServerCount = (void *)GetProcAddress( steam.dll, "SteamAPI_ISteamMatchmakingServers_GetServerCount" );
		steam.IsRefreshing = (void *)GetProcAddress( steam.dll, "SteamAPI_ISteamMatchmakingServers_IsRefreshing" );
		steam.ReleaseRequest = (void *)GetProcAddress( steam.dll, "SteamAPI_ISteamMatchmakingServers_ReleaseRequest" );
		steam.CancelQuery = (void *)GetProcAddress( steam.dll, "SteamAPI_ISteamMatchmakingServers_CancelQuery" );
#undef MM_SYM
	}

	Log( "Initializing Steam with AppID %d...", app_id );
	int res = steam.InitFlat( err );
	if( res != 0 )
	{
		Log( "error: SteamAPI_InitFlat failed (%d): %s", res, err );
		Log( "       is Steam running and logged in with an account that owns this game?" );
		return 0;
	}

	steam.user = steam.SteamUser( );
	if( !steam.user )
	{
		Log( "error: SteamUser interface unavailable" );
		return 0;
	}
	steam.app_id = app_id;
	Log( "Steam ready, SteamID %llu", (unsigned long long)steam.GetSteamID( steam.user ));

	{
		typedef void *(__cdecl *acc_t)( void );
		acc_t mmf = (acc_t)(void *)GetProcAddress( steam.dll, "SteamAPI_SteamMatchmaking_v009" );
		acc_t utf = (acc_t)(void *)GetProcAddress( steam.dll, "SteamAPI_SteamUtils_v010" );
		acc_t nuf = (acc_t)(void *)GetProcAddress( steam.dll, "SteamAPI_SteamNetworkingUtils_SteamAPI_v004" );
		acc_t frf = (acc_t)(void *)GetProcAddress( steam.dll, "SteamAPI_SteamFriends_v018" );
		acc_t msf = (acc_t)(void *)GetProcAddress( steam.dll, "SteamAPI_SteamNetworkingMessages_SteamAPI_v002" );
		acc_t svf = (acc_t)(void *)GetProcAddress( steam.dll, "SteamAPI_SteamMatchmakingServers_v002" );
		steam.servers = svf ? svf( ) : NULL;
		steam.msgs = msf ? msf( ) : NULL;
		steam.mm = mmf ? mmf( ) : NULL;
		steam.utils = utf ? utf( ) : NULL;
		steam.netutils = nuf ? nuf( ) : NULL;
		steam.friends = frf ? frf( ) : NULL;
		if( !steam.mm || !steam.utils || !steam.netutils || !steam.friends || !steam.RequestLobbyList
			|| !steam.EstimatePing || !steam.GetAPICallResult || !steam.GetFriendPersonaName )
			Log( "warning: matchmaking interfaces unavailable" );
		else
			steam.InitRelayNetworkAccess( steam.netutils ); /* start measuring relay pings early */
	}
	return 1;
}

static int ParseAddr( const char *s, uint32_t *ip, uint16_t *port )
{
	unsigned a, b, c, d, p;
	if( sscanf( s, "%u.%u.%u.%u:%u", &a, &b, &c, &d, &p ) != 5 || a > 255 || b > 255 || c > 255 || d > 255 || p > 65535 )
		return 0;
	*ip = ( a << 24 ) | ( b << 16 ) | ( c << 8 ) | d; /* host order, as Steamworks expects */
	*port = (uint16_t)p;
	return 1;
}

static int SendAll( SOCKET s, const char *data, int len )
{
	while( len > 0 )
	{
		int n = send( s, data, len, 0 );
		if( n == SOCKET_ERROR )
			return 0;
		data += n;
		len -= n;
	}
	return 1;
}

static int SendFrame( SOCKET s, const void *payload, uint16_t len )
{
	char hdr[6];
	memcpy( hdr, FRAME_HEADER, 4 );
	hdr[4] = (char)( len & 0xff );
	hdr[5] = (char)( len >> 8 );
	return SendAll( s, hdr, 6 ) && SendAll( s, payload, len );
}

typedef enum { ST_IDLE, ST_ACTIVE, ST_TICKET } state_t;
typedef enum { RES_CONTINUE, RES_TERMINATE, RES_ERROR } result_t;

typedef struct
{
	SOCKET sock;
	state_t state;
	int32_t challenge;
	uint32_t ip;
	uint16_t port;
	int am_live;          /* playing the ranked match recorded in active_match.txt */
	int startup_checked;  /* leftover abandon checked for this game session */
	DWORD last_am_tick;
} session_t;

/* ===================== ranked match records (cstest) =====================
 Files in <game>\cstrike\ranked\, signed with ranked_sig.h:
 - active_match.txt: the ranked match a (non-host) player belongs to. While
   the player is out of it (left, connection lost, game closed), "deadline"
   is the end of the reconnection window (5 min); after it the abandon is
   confirmed. "heartbeat" is refreshed while playing so a crash/closed game
   still gets a window from the last moment it was in the match.
     am1|lobby|host|map|myteam|hostteam|deadline|heartbeat|sig
 - hosts.txt: host reputation seen by this player as a witness. Every host
   that broke a match costs +10 ms in host elections, every full match
   hosted afterwards gives 5 ms back.
     rep1|steamid|penalty_ms|sig
*/
#define AM_RECONNECT_SECONDS 300
#define REP_STRIKE_MS 10
#define REP_CLEAN_MS  5
#define REP_LAST_RESORT_MS 30 /* from 3 strikes: host only if nobody else can */

typedef struct
{
	unsigned long long lobby, host;
	char map[32];
	int myteam, hostteam;
	long long deadline, heartbeat;
} active_match_t;

static void Ranked_File( char *out, size_t size, const char *name )
{
	char exe[MAX_PATH], *slash;
	GetModuleFileNameA( NULL, exe, sizeof( exe ));
	if(( slash = strrchr( exe, '\\' ))) *slash = 0;
	snprintf( out, size, "%s\\cstrike\\ranked\\%s", exe, name );
}

static int AM_Read( active_match_t *am )
{
	char path[MAX_PATH * 2], line[512];
	memset( am, 0, sizeof( *am ));
	Ranked_File( path, sizeof( path ), "active_match.txt" );
	FILE *f = fopen( path, "r" );
	if( !f )
		return 0;
	int ok = fgets( line, sizeof( line ), f ) != NULL;
	fclose( f );
	if( !ok )
		return 0;
	line[strcspn( line, "\r\n" )] = 0;

	const char *bar = strrchr( line, '|' );
	char sig[33];
	if( !bar || strncmp( line, "am1|", 4 ))
		return 0;
	rsig_sign( line, (size_t)( bar - line ), sig );
	if( strncmp( sig, bar + 1, 32 ))
	{
		Log( "ranked: active_match.txt was edited, ignored" );
		return 0;
	}
	return sscanf( line, "am1|%llu|%llu|%31[^|]|%d|%d|%lld|%lld|", &am->lobby, &am->host, am->map,
		&am->myteam, &am->hostteam, &am->deadline, &am->heartbeat ) == 7;
}

static void AM_Write( const active_match_t *am )
{
	char path[MAX_PATH * 2], dir[MAX_PATH * 2], body[400], sig[33];
	Ranked_File( dir, sizeof( dir ), "" );
	CreateDirectoryA( dir, NULL );
	Ranked_File( path, sizeof( path ), "active_match.txt" );
	snprintf( body, sizeof( body ), "am1|%llu|%llu|%s|%d|%d|%lld|%lld", am->lobby, am->host, am->map,
		am->myteam, am->hostteam, am->deadline, am->heartbeat );
	rsig_sign( body, strlen( body ), sig );
	FILE *f = fopen( path, "w" );
	if( f )
	{
		fprintf( f, "%s|%s\n", body, sig );
		fclose( f );
	}
}

static void AM_Delete( void )
{
	char path[MAX_PATH * 2];
	Ranked_File( path, sizeof( path ), "active_match.txt" );
	DeleteFileA( path );
}

static int Ranked_SnapshotExists( void )
{
	char path[MAX_PATH * 2];
	Ranked_File( path, sizeof( path ), "current.txt" );
	return GetFileAttributesA( path ) != INVALID_FILE_ATTRIBUTES;
}

/* host reputation */
static int Rep_Get( unsigned long long id )
{
	char path[MAX_PATH * 2], line[256];
	int pen = 0;
	Ranked_File( path, sizeof( path ), "hosts.txt" );
	FILE *f = fopen( path, "r" );
	if( !f )
		return 0;
	while( fgets( line, sizeof( line ), f ))
	{
		unsigned long long sid;
		int p;
		line[strcspn( line, "\r\n" )] = 0;
		const char *bar = strrchr( line, '|' );
		char sig[33];
		if( !bar || strncmp( line, "rep1|", 5 ))
			continue;
		rsig_sign( line, (size_t)( bar - line ), sig );
		if( strncmp( sig, bar + 1, 32 ))
			continue;
		if( sscanf( line, "rep1|%llu|%d|", &sid, &p ) == 2 && sid == id )
			pen = p;
	}
	fclose( f );
	return pen;
}

static void Rep_Add( unsigned long long id, int delta )
{
	char path[MAX_PATH * 2], dir[MAX_PATH * 2], line[256];
	static char keep[256][128];
	int n = 0, pen = Rep_Get( id ) + delta;
	if( pen < 0 ) pen = 0;

	Ranked_File( dir, sizeof( dir ), "" );
	CreateDirectoryA( dir, NULL );
	Ranked_File( path, sizeof( path ), "hosts.txt" );
	FILE *f = fopen( path, "r" );
	if( f )
	{
		while( fgets( line, sizeof( line ), f ) && n < 255 )
		{
			unsigned long long sid;
			line[strcspn( line, "\r\n" )] = 0;
			if( sscanf( line, "rep1|%llu|", &sid ) == 1 && sid != id )
				snprintf( keep[n++], sizeof( keep[0] ), "%s", line );
		}
		fclose( f );
	}
	f = fopen( path, "w" );
	if( !f )
		return;
	for( int i = 0; i < n; i++ )
		fprintf( f, "%s\n", keep[i] );
	if( pen > 0 )
	{
		char body[96], sig[33];
		snprintf( body, sizeof( body ), "rep1|%llu|%d", id, pen );
		rsig_sign( body, strlen( body ), sig );
		fprintf( f, "%s|%s\n", body, sig );
	}
	fclose( f );
	Log( "ranked: host %llu reputation penalty now %d ms", id, pen );
}

/* ===================== matchmaking (cstest extension) =====================
 client -> broker : sb_mm_find <version> <size> <maxping>   |  sb_mm_cancel
                    sb_mm_serve <port>  (host: the listen server is up)
                    sb_mm_accept | sb_mm_decline  (match confirmation)
 broker -> client : "sb_mm\n" + one text line:
     searching <members> <size> <ping-to-lobby-owner or -1>
     found <host-steamid> <worst-ping-ms> <is-me 0|1> <map> <host-name>
     assign <127.0.0.1:port|self> <team 1|2>   (host: team of a relayed player)
     relay <ip:port>   (non-host: connect the game to this local relay port)
     confirm <seconds-left> <accepted> <players> <i-accepted 0|1>
     idle [declined|timeout]
     error <message>
 A player joins a lobby only if its estimated ping to the lobby owner is
 below maxping, so the owner is always a valid host. When the lobby is full,
 the owner computes the ping matrix (Steam ping locations, no packets
 exchanged) and elects the host whose worst ping to the others is lowest.
*/
#define MM_KEY            "cstest_mm"
#define MM_MAXPLAYERS            32
#define CB_LOBBY_ENTER    504
#define CB_LOBBY_MATCH    510
#define CB_LOBBY_CREATED  513
#define LOBBY_INVISIBLE   3
#define DISTANCE_DEFAULT  1
#define ROOM_ENTER_OK     1

typedef enum { MM_IDLE, MM_RELAY, MM_LIST, MM_CREATE, MM_JOIN, MM_LOBBY, MM_FOUND, MM_FOLLOW } mmstate_t;

/* party (group of friends searching together), see Party_* below */
typedef enum { P_NONE, P_CREATE, P_JOIN, P_IN } pstate_t;
static struct
{
	pstate_t state;
	uint64_t lobby, call;
	char pending_invite[32];   /* friend to invite once our party lobby exists */
	uint64_t invite_call;      /* periodic search for lobbies inviting us */
	DWORD last_invite_scan, last_friends, last_status, last_rp_request;
	uint64_t offered;          /* invite shown to the player */
	uint64_t ignored[16];
	int nignored;
	char last_friends_line[600], last_party_line[600], last_invite_line[160];
	char where[64];            /* CS:OPS: public server we play on ("" = none), from the game */
	char followed[64];         /* member: leader server we already followed */
} party;

static int Party_Size( void );
static int Party_IsLeader( void );
static void Party_Publish( const char *key, const char *value );

typedef struct { uint8_t data[512]; } pingloc_t;

#pragma pack( push, 8 )
typedef struct { uint32_t count; } lobbymatchlist_t;
typedef struct { int32_t result; uint64_t lobby; } lobbycreated_t;
typedef struct { uint64_t lobby; uint32_t perms; uint8_t locked; uint32_t response; } lobbyenter_t;
#pragma pack( pop )

static struct
{
	mmstate_t state;
	char version[96];
	int size, maxping;
	int mapmask, elo;     /* maps this player accepts (bit per pool map), its ELO */
	uint64_t call, lobby;
	uint64_t candidates[64];
	int ncandidates, next_candidate;
	pingloc_t myloc;
	char mylocstr[1024];
	DWORD start, last_status;
	char last_line[256];
	uint64_t host; /* elected host, once found */
	uint64_t scan_call; /* periodic search while alone in our lobby */
	DWORD last_scan;
	int published_n;

	/* match confirmation (every player must accept within MM_CONFIRM_SECONDS) */
	char seen_confirm[16];   /* confirmation round we're answering */
	DWORD confirm_seen_at;
	int accepted;
	char owner_confirm[16];  /* round we started as owner */
	DWORD owner_confirm_at;

	int rejoin;              /* reconnecting to a match in progress (no lobby needed) */
	int follow;              /* party member: follows the leader's search */
	char followed[32];       /* match lobby we already followed (no re-follow after the match) */
	int hostcheck;           /* lost the server: is it the host's fault? */
	int final_sent;          /* CS:OPS: final score of the match relayed to the game */
	DWORD hostcheck_at;
	DWORD last_rep;
} mm;

#define MM_CONFIRM_SECONDS 20

static int MM_LobbyCompatible( uint64_t id, int *ping_out );
static int MM_TeamOf( uint64_t id );

/* ---- relay ----
 Game traffic between lobby members goes through SteamNetworkingMessages
 (channel 0), i.e. Steam Datagram Relay: no open ports, IPs stay hidden.
 Client: the game connects to 127.0.0.1:<proxy port>, packets go to the host.
 Host: each remote player gets its own local UDP socket towards the listen
 server, so the server sees one 127.0.0.1:<port> address per player. */
#define RELAY_SEND_FLAGS ( 0 /* unreliable */ | 1 /* no nagle */ | 32 /* auto-restart broken session */ )
#define RELAY_MAX_PEERS  32

typedef struct { int32_t type; int32_t size; union { uint64_t id64; uint8_t raw[128]; } u; } netident_t;
typedef struct { void *data; int32_t size; uint32_t conn; netident_t peer; } netmsg_t; /* leading fields of SteamNetworkingMessage_t */

static struct
{
	int active, is_host, serving, announced;
	SOCKET proxy;              /* client */
	struct sockaddr_in game;   /* client: where the game talks from */
	int have_game;
	struct sockaddr_in server; /* host: local listen server */
	struct { uint64_t id; SOCKET s; } peers[RELAY_MAX_PEERS];
	int npeers;
	unsigned long long up, down;
	DWORD last_stats, last_hello;
	int got_from_host, send_errors;
} relay;

static void MM_Send( session_t *s, const char *fmt, ... )
{
	char line[512], payload[600];
	va_list ap;
	va_start( ap, fmt );
	vsnprintf( line, sizeof( line ), fmt, ap );
	va_end( ap );
	if( !strcmp( line, mm.last_line ) && GetTickCount( ) - mm.last_status < 1000 )
		return;
	strncpy( mm.last_line, line, sizeof( mm.last_line ) - 1 );
	mm.last_status = GetTickCount( );
	(void)payload; (void)s;
	printf( "%s\n", line ); /* read by the ticket broker and relayed to the game */
	fflush( stdout );
	Log( "mm: %s", line );
}

static void Relay_Stop( void );
static void Relay_Start( int is_host );

static void MM_Leave( void )
{
	Relay_Stop( );
	mm.seen_confirm[0] = mm.owner_confirm[0] = 0;
	mm.accepted = 0;
	mm.rejoin = mm.hostcheck = mm.follow = mm.final_sent = 0;
	if( mm.lobby && steam.mm )
	{
		Log( "mm: leaving lobby %llu", (unsigned long long)mm.lobby );
		steam.LeaveLobby( steam.mm, mm.lobby );
	}
	mm.lobby = 0;
	mm.state = MM_IDLE;
}

static int MM_PingTo( const char *locstr )
{
	pingloc_t other;
	if( !locstr || !*locstr || !steam.ParsePingLocation( steam.netutils, locstr, &other ))
		return -1;
	return steam.EstimatePing( steam.netutils, &mm.myloc, &other );
}

/* call result helper: 1 = done (ok), 0 = pending, -1 = failed */
static int MM_CallResult( void *out, int size, int cb )
{
	uint8_t failed = 0;
	if( !steam.IsAPICallCompleted( steam.utils, mm.call, &failed ))
		return failed ? -1 : 0;
	if( failed || !steam.GetAPICallResult( steam.utils, mm.call, out, size, cb, &failed ) || failed )
		return -1;
	return 1;
}

static uint64_t MM_ListRequest( void )
{
	steam.AddStringFilter( steam.mm, MM_KEY, mm.version, 0 /* equal */ );
	steam.AddSlotsFilter( steam.mm, Party_Size( ) > 1 && Party_IsLeader( ) ? Party_Size( ) : 1 );
	steam.AddDistanceFilter( steam.mm, DISTANCE_DEFAULT );
	return steam.RequestLobbyList( steam.mm );
}

static void MM_RequestList( void )
{
	mm.call = MM_ListRequest( );
	mm.state = MM_LIST;
}

/* Two players starting at the same time both find nothing and each open a
   lobby. While alone in our lobby we keep searching: we move to another
   suitable lobby if it already has several players, or, between two lone
   players, the one whose lobby has the higher id moves (deterministic, so
   they don't swap and miss each other again). */
static void MM_Rescan( void )
{
	uint8_t failed = 0;

	if( !mm.scan_call )
	{
		if( GetTickCount( ) - mm.last_scan < 5000 )
			return;
		mm.last_scan = GetTickCount( );
		mm.scan_call = MM_ListRequest( );
		return;
	}

	if( !steam.IsAPICallCompleted( steam.utils, mm.scan_call, &failed ))
		return;

	lobbymatchlist_t r = { 0 };
	int ok = !failed && steam.GetAPICallResult( steam.utils, mm.scan_call, &r, sizeof( r ), CB_LOBBY_MATCH, &failed ) && !failed;
	mm.scan_call = 0;
	if( !ok )
		return;

	for( uint32_t i = 0; i < r.count; i++ )
	{
		uint64_t id = steam.GetLobbyByIndex( steam.mm, (int)i );
		if( id == mm.lobby )
			continue;

		const char *nstr = steam.GetLobbyData( steam.mm, id, "n" );
		int n = nstr && *nstr ? atoi( nstr ) : 1;
		if( n <= 1 && id > mm.lobby )
			continue; /* the other lone player will come to us */

		int ping;
		if( !MM_LobbyCompatible( id, &ping ))
			continue;

		Log( "mm: moving to lobby %llu (%d player(s), ping to owner %d ms)", (unsigned long long)id, n, ping );
		steam.LeaveLobby( steam.mm, mm.lobby );
		mm.lobby = 0;
		mm.ncandidates = mm.next_candidate = 0; /* if the join fails, open a new lobby */
		mm.call = steam.JoinLobby( steam.mm, id );
		mm.state = MM_JOIN;
		return;
	}
}

/* competitive map pool, same order as the engine (cl_steam.c) */
static const char *mm_pool[] = { "de_dust2", "de_inferno", "de_nuke", "de_train", "de_cbble", "de_aztec" };
#define MM_POOL_COUNT ( (int)( sizeof( mm_pool ) / sizeof( mm_pool[0] )))

/* ELO gap accepted with a lobby: grows with the time spent searching */
static int MM_EloWindow( void )
{
	int sec = (int)(( GetTickCount( ) - mm.start ) / 1000 );
	int w = 150 + 50 * ( sec / 20 );
	return w > 1000 ? 1000 : w;
}

/* can we play in this lobby: common map, ELO close enough, owner close enough */
static int MM_LobbyCompatible( uint64_t id, int *ping_out )
{
	const char *m = steam.GetLobbyData( steam.mm, id, "maps" );
	const char *e = steam.GetLobbyData( steam.mm, id, "elo" );
	int maps = m && *m ? atoi( m ) : 0xFF;
	int elo = e && *e ? atoi( e ) : mm.elo;
	int ping = MM_PingTo( steam.GetLobbyData( steam.mm, id, "loc" ));

	if( ping_out ) *ping_out = ping;
	if( !( maps & mm.mapmask ))
		return 0;
	if( abs( elo - mm.elo ) > MM_EloWindow( ))
		return 0;
	if( ping < 0 || ping > mm.maxping )
		return 0;
	return 1;
}

static void MM_TryNextCandidate( session_t *s )
{
	while( mm.next_candidate < mm.ncandidates )
	{
		uint64_t id = mm.candidates[mm.next_candidate++];
		int ping;
		if( !MM_LobbyCompatible( id, &ping ))
		{
			Log( "mm: skip lobby %llu (ping %d ms, maps %s, elo %s, my window %d)", (unsigned long long)id, ping,
				steam.GetLobbyData( steam.mm, id, "maps" ), steam.GetLobbyData( steam.mm, id, "elo" ), MM_EloWindow( ));
			continue;
		}
		Log( "mm: joining lobby %llu (ping to owner %d ms)", (unsigned long long)id, ping );
		mm.call = steam.JoinLobby( steam.mm, id );
		mm.state = MM_JOIN;
		return;
	}
	/* nobody suitable: open our own lobby */
	mm.call = steam.CreateLobby( steam.mm, LOBBY_INVISIBLE, mm.size );
	mm.state = MM_CREATE;
	(void)s;
}

static void MM_EnterLobby( uint64_t lobby )
{
	mm.lobby = lobby;
	mm.state = MM_LOBBY;
	mm.scan_call = 0;
	mm.last_scan = GetTickCount( );
	mm.published_n = -1;
	steam.SetLobbyMemberData( steam.mm, lobby, "loc", mm.mylocstr );
	{
		char tmp[16];
		snprintf( tmp, sizeof( tmp ), "%d", mm.mapmask );
		steam.SetLobbyMemberData( steam.mm, lobby, "maps", tmp );
		snprintf( tmp, sizeof( tmp ), "%d", mm.elo );
		steam.SetLobbyMemberData( steam.mm, lobby, "elo", tmp );
		if( party.state == P_IN && Party_Size( ) > 1 )
		{
			char pid[32];
			snprintf( pid, sizeof( pid ), "%llu", (unsigned long long)party.lobby );
			steam.SetLobbyMemberData( steam.mm, lobby, "party", pid ); /* same team at the election */
			if( Party_IsLeader( ))
			{
				char lid[32];
				snprintf( lid, sizeof( lid ), "%llu", (unsigned long long)lobby );
				Party_Publish( "mm_lobby", lid ); /* the members follow us there */
			}
		}
	}
}

/* owner: elect the host when the lobby is full */
static void MM_Elect( void )
{
	uint64_t ids[MM_MAXPLAYERS];
	pingloc_t locs[MM_MAXPLAYERS];
	int n = steam.GetNumLobbyMembers( steam.mm, mm.lobby );
	if( n > MM_MAXPLAYERS ) n = MM_MAXPLAYERS;

	for( int i = 0; i < n; i++ )
	{
		ids[i] = steam.GetLobbyMemberByIndex( steam.mm, mm.lobby, i );
		const char *l = steam.GetLobbyMemberData( steam.mm, mm.lobby, ids[i], "loc" );
		if( !l || !*l || !steam.ParsePingLocation( steam.netutils, l, &locs[i] ))
			return; /* someone hasn't published a location yet */
	}

	int best = -1, best_worst = 1 << 30, best_score = 1 << 30;
	for( int h = 0; h < n; h++ )
	{
		int worst = 0;
		for( int j = 0; j < n; j++ )
		{
			if( j == h ) continue;
			int p = steam.EstimatePing( steam.netutils, &locs[h], &locs[j] );
			if( p < 0 ) p = 9999;
			if( p > worst ) worst = p;
		}
		/* host reputation reported by the witnesses in this lobby (highest wins) */
		int pen = 0;
		char key[32];
		snprintf( key, sizeof( key ), "%llu:", (unsigned long long)ids[h] );
		for( int j = 0; j < n; j++ )
		{
			const char *r = steam.GetLobbyMemberData( steam.mm, mm.lobby, ids[j], "rep" );
			const char *e = r ? strstr( r, key ) : NULL;
			if( e && atoi( e + strlen( key )) > pen )
				pen = atoi( e + strlen( key ));
		}
		int score = worst > mm.maxping ? 1 << 20 : worst + pen + ( pen >= REP_LAST_RESORT_MS ? 1000 : 0 );
		Log( "mm: candidate host %llu worst ping %d ms, reputation +%d ms, score %d", (unsigned long long)ids[h], worst, pen, score );
		if( score < best_score ) { best_score = score; best_worst = worst; best = h; }
	}
	if( best < 0 || best_worst > mm.maxping )
	{
		Log( "mm: no host under %d ms (best %d)", mm.maxping, best_worst );
		return;
	}

	/* map: drawn among the maps every player accepts */
	{
		const char *m = steam.GetLobbyData( steam.mm, mm.lobby, "maps" );
		int maps = ( m && *m ? atoi( m ) : mm.mapmask ) & (( 1 << MM_POOL_COUNT ) - 1 );
		int choices[MM_POOL_COUNT], nc = 0;
		for( int i = 0; i < MM_POOL_COUNT; i++ )
			if( maps & ( 1 << i ))
				choices[nc++] = i;
		const char *map = nc ? mm_pool[choices[fastrand32( ) % nc]] : mm_pool[0];
		steam.SetLobbyData( steam.mm, mm.lobby, "map", map );
		Log( "mm: map %s (common maps mask %d)", map, maps );
	}

	/* teams: parties stay together; groups (parties, then solo players) are
	   placed by size and ELO into the team with room and the lower ELO total */
	{
		int elo[MM_MAXPLAYERS], group[MM_MAXPLAYERS], team_of[MM_MAXPLAYERS];
		char pid[MM_MAXPLAYERS][32];
		char teams[MM_MAXPLAYERS * 24] = "";
		int ngroups = 0, gsize[MM_MAXPLAYERS], gelo[MM_MAXPLAYERS], gorder[MM_MAXPLAYERS];

		for( int i = 0; i < n; i++ )
		{
			const char *e = steam.GetLobbyMemberData( steam.mm, mm.lobby, ids[i], "elo" );
			const char *pa = steam.GetLobbyMemberData( steam.mm, mm.lobby, ids[i], "party" );
			elo[i] = e && *e ? atoi( e ) : 1000;
			snprintf( pid[i], sizeof( pid[i] ), "%s", pa ? pa : "" );
			group[i] = -1;
			for( int j = 0; j < i && pid[i][0]; j++ )
				if( !strcmp( pid[i], pid[j] ))
				{
					group[i] = group[j];
					break;
				}
			if( group[i] < 0 )
			{
				group[i] = ngroups;
				gsize[ngroups] = 0;
				gelo[ngroups] = 0;
				ngroups++;
			}
			gsize[group[i]]++;
			gelo[group[i]] += elo[i];
		}
		for( int g = 0; g < ngroups; g++ )
			gorder[g] = g;
		for( int a = 0; a < ngroups; a++ ) /* bigger groups first, then stronger */
			for( int b = a + 1; b < ngroups; b++ )
				if( gsize[gorder[b]] > gsize[gorder[a]] || ( gsize[gorder[b]] == gsize[gorder[a]] && gelo[gorder[b]] > gelo[gorder[a]] ))
				{
					int t = gorder[a]; gorder[a] = gorder[b]; gorder[b] = t;
				}

		int count[3] = { 0 }, total[3] = { 0 };
		const int cap = ( n + 1 ) / 2;
		const int swap = fastrand32( ) & 1; /* which side plays T */
		for( int k = 0; k < ngroups; k++ )
		{
			int g = gorder[k], t;
			int fit1 = count[1] + gsize[g] <= cap, fit2 = count[2] + gsize[g] <= cap;
			if( fit1 && fit2 )
				t = total[1] < total[2] || ( total[1] == total[2] && count[1] <= count[2] ) ? 1 : 2;
			else
				t = fit1 ? 1 : ( fit2 ? 2 : ( count[1] <= count[2] ? 1 : 2 ));
			count[t] += gsize[g];
			total[t] += gelo[g];
			for( int i = 0; i < n; i++ )
				if( group[i] == g )
					team_of[i] = swap ? 3 - t : t;
		}
		for( int i = 0; i < n; i++ )
		{
			size_t l = strlen( teams );
			snprintf( teams + l, sizeof( teams ) - l, "%s%llu:%d", l ? "," : "", (unsigned long long)ids[i], team_of[i] );
		}
		steam.SetLobbyData( steam.mm, mm.lobby, "teams", teams );
		Log( "mm: teams %s", teams );
	}

	char buf[64];
	snprintf( buf, sizeof( buf ), "%llu", (unsigned long long)ids[best] );
	steam.SetLobbyData( steam.mm, mm.lobby, "hostping", ( snprintf( buf + 32, 32, "%d", best_worst ), buf + 32 ));
	steam.SetLobbyData( steam.mm, mm.lobby, "host", buf );
	steam.SetLobbyJoinable( steam.mm, mm.lobby, 0 );
}

/* lost the server during a ranked match: was it the host? (all non-host
   players flag "lost" in the lobby; the host gone from the lobby or most
   players losing the server at the same time means a host failure) */
static void MM_HostCheck( void )
{
	int n = steam.GetNumLobbyMembers( steam.mm, mm.lobby ), lost = 0, others = 0, host_here = 0;
	uint64_t me = steam.GetSteamID( steam.user );

	for( int i = 0; i < n; i++ )
	{
		uint64_t id = steam.GetLobbyMemberByIndex( steam.mm, mm.lobby, i );
		if( id == mm.host ) { host_here = 1; continue; }
		others++;
		const char *l = steam.GetLobbyMemberData( steam.mm, mm.lobby, id, "lost" );
		if( l && !strcmp( l, "1" ))
			lost++;
	}

	if( !mm.lobby || !host_here || ( others > 0 && lost * 2 >= others && lost >= ( others > 1 ? 2 : 1 )))
	{
		int bonus = MM_TeamOf( me ) && MM_TeamOf( me ) != MM_TeamOf( mm.host ) ? 3 : 0;
		Log( "mm: host failure (host %s, %d/%d players lost the server): match cancelled", host_here ? "present" : "gone", lost, others );
		Rep_Add( mm.host, REP_STRIKE_MS );
		mm.hostcheck = 0;
		mm.last_line[0] = 0;
		MM_Send( NULL, "hostlost %d", bonus );
		return;
	}
	if( GetTickCount( ) - mm.hostcheck_at > 15000 )
	{
		Log( "mm: only we lost the server (%d/%d): our connection, reconnect window applies", lost, others );
		steam.SetLobbyMemberData( steam.mm, mm.lobby, "lost", "0" );
		mm.hostcheck = 0;
		mm.last_line[0] = 0;
		MM_Send( NULL, "selflost" );
	}
}

static void MM_Frame( session_t *s )
{
	if( mm.state == MM_FOUND && mm.hostcheck )
		MM_HostCheck( );

	/* party member: follow the leader's search */
	if( mm.follow && ( mm.state == MM_FOLLOW || mm.state == MM_LOBBY ))
	{
		const char *search = party.lobby ? steam.GetLobbyData( steam.mm, party.lobby, "search" ) : NULL;
		const char *target = party.lobby ? steam.GetLobbyData( steam.mm, party.lobby, "mm_lobby" ) : NULL;
		if( !search || strcmp( search, "1" ))
		{
			Log( "mm: the party leader stopped the search" );
			MM_Leave( );
			mm.last_line[0] = 0;
			MM_Send( s, "idle" );
			return;
		}
		uint64_t want = target && *target ? strtoull( target, NULL, 10 ) : 0;
		if( want && want != mm.lobby && mm.state != MM_JOIN )
		{
			snprintf( mm.followed, sizeof( mm.followed ), "%s", target );
			if( mm.lobby )
			{
				steam.LeaveLobby( steam.mm, mm.lobby );
				mm.lobby = 0;
			}
			Log( "mm: following the party leader to lobby %llu", (unsigned long long)want );
			mm.call = steam.JoinLobby( steam.mm, want );
			mm.state = MM_JOIN;
			return;
		}
		if( mm.state == MM_FOLLOW )
		{
			MM_Send( s, "searching %d %d -1", Party_Size( ), mm.size );
			return;
		}
	}
	/* CS:OPS: the host publishes the final score of the match in its lobby member
	   data ("final <group that started T> <group that started CT>"). A player who
	   left the match (reconnection window) gets his real result from it. */
	if( mm.state == MM_FOUND && mm.lobby && mm.host && !mm.final_sent && is_mm_helper )
	{
		const char *f = steam.GetLobbyMemberData( steam.mm, mm.lobby, mm.host, "final" );
		int a, b;
		if( f && sscanf( f, "%d %d", &a, &b ) == 2 )
		{
			mm.final_sent = 1;
			mm.last_line[0] = 0;
			MM_Send( s, "final %d %d", a, b );
		}
	}

	if( mm.state == MM_IDLE || mm.state == MM_FOUND )
		return;

	switch( mm.state )
	{
	case MM_RELAY:
	{
		float age = steam.GetLocalPingLocation( steam.netutils, &mm.myloc );
		if( age >= 0.0f )
		{
			steam.PingLocationToString( steam.netutils, &mm.myloc, mm.mylocstr, sizeof( mm.mylocstr ));
			Log( "mm: ping location ready" );
			if( mm.follow )
				mm.state = MM_FOLLOW; /* party member: join the leader's lobby */
			else
				MM_RequestList( );
		}
		else if( GetTickCount( ) - mm.start > 30000 )
		{
			MM_Send( s, "error Steam relay network unavailable" );
			mm.state = MM_IDLE;
		}
		else MM_Send( s, "searching 0 %d -1", mm.size );
		break;
	}
	case MM_LIST:
	{
		lobbymatchlist_t r;
		int st = MM_CallResult( &r, sizeof( r ), CB_LOBBY_MATCH );
		if( st == 0 ) break;
		mm.ncandidates = 0;
		mm.next_candidate = 0;
		if( st > 0 )
			for( uint32_t i = 0; i < r.count && mm.ncandidates < 64; i++ )
				mm.candidates[mm.ncandidates++] = steam.GetLobbyByIndex( steam.mm, (int)i );
		Log( "mm: %d lobbies found", mm.ncandidates );
		MM_TryNextCandidate( s );
		break;
	}
	case MM_CREATE:
	{
		lobbycreated_t r;
		int st = MM_CallResult( &r, sizeof( r ), CB_LOBBY_CREATED );
		if( st == 0 ) break;
		if( st < 0 || r.result != 1 )
		{
			MM_Send( s, "error could not create lobby (%d)", st < 0 ? -1 : r.result );
			mm.state = MM_IDLE;
			break;
		}
		char tmp[16];
		steam.SetLobbyData( steam.mm, r.lobby, MM_KEY, mm.version );
		snprintf( tmp, sizeof( tmp ), "%d", mm.maxping );
		steam.SetLobbyData( steam.mm, r.lobby, "maxping", tmp );
		steam.SetLobbyData( steam.mm, r.lobby, "loc", mm.mylocstr );
		Log( "mm: created lobby %llu", (unsigned long long)r.lobby );
		MM_EnterLobby( r.lobby );
		break;
	}
	case MM_JOIN:
	{
		lobbyenter_t r;
		int st = MM_CallResult( &r, sizeof( r ), CB_LOBBY_ENTER );
		if( st == 0 ) break;
		if( st < 0 || r.response != ROOM_ENTER_OK )
		{
			Log( "mm: join failed (%d), next lobby", st < 0 ? -1 : (int)r.response );
			if( mm.follow )
				mm.state = MM_FOLLOW;
			else
				MM_TryNextCandidate( s );
			break;
		}
		MM_EnterLobby( r.lobby );
		break;
	}
	case MM_LOBBY:
	{
		uint64_t me = steam.GetSteamID( steam.user );
		uint64_t owner = steam.GetLobbyOwner( steam.mm, mm.lobby );
		int n = steam.GetNumLobbyMembers( steam.mm, mm.lobby );
		const char *host = steam.GetLobbyData( steam.mm, mm.lobby, "host" );

		if( host && *host )
		{
			uint64_t hid = strtoull( host, NULL, 10 );
			const char *hp = steam.GetLobbyData( steam.mm, mm.lobby, "hostping" );
			const char *name = steam.GetFriendPersonaName( steam.friends, hid );
			mm.state = MM_FOUND;
			mm.host = hid;
			mm.last_line[0] = 0;
			const char *map = steam.GetLobbyData( steam.mm, mm.lobby, "map" );
			MM_Send( s, "found %llu %s %d %s %s", (unsigned long long)hid, hp && *hp ? hp : "0", hid == me, map && *map ? map : "de_dust2", name ? name : "?" );
			Relay_Start( hid == me );
			if( hid != me )
			{
				active_match_t am;
				memset( &am, 0, sizeof( am ));
				am.lobby = mm.lobby;
				am.host = hid;
				snprintf( am.map, sizeof( am.map ), "%s", map && *map ? map : "de_dust2" );
				am.myteam = MM_TeamOf( me );
				am.hostteam = MM_TeamOf( hid );
				am.heartbeat = (long long)time( NULL );
				AM_Write( &am );
			}
			break;
		}

		if( owner == me )
		{
			/* ownership may have moved to us: keep the lobby anchor up to date */
			const char *l = steam.GetLobbyData( steam.mm, mm.lobby, "loc" );
			if( !l || strcmp( l, mm.mylocstr ))
				steam.SetLobbyData( steam.mm, mm.lobby, "loc", mm.mylocstr );
			if( n != mm.published_n )
			{
				char tmp[16];
				snprintf( tmp, sizeof( tmp ), "%d", n );
				steam.SetLobbyData( steam.mm, mm.lobby, "n", tmp );
				mm.published_n = n;
			}
			{
				/* maps every member accepts, average ELO */
				int maps = 0xFF, elo_sum = 0, elo_n = 0;
				char tmp[16];
				for( int i = 0; i < n; i++ )
				{
					uint64_t mid = steam.GetLobbyMemberByIndex( steam.mm, mm.lobby, i );
					const char *m = steam.GetLobbyMemberData( steam.mm, mm.lobby, mid, "maps" );
					const char *e = steam.GetLobbyMemberData( steam.mm, mm.lobby, mid, "elo" );
					if( m && *m ) maps &= atoi( m );
					if( e && *e ) { elo_sum += atoi( e ); elo_n++; }
				}
				snprintf( tmp, sizeof( tmp ), "%d", maps );
				const char *cur = steam.GetLobbyData( steam.mm, mm.lobby, "maps" );
				if( !cur || strcmp( cur, tmp ))
					steam.SetLobbyData( steam.mm, mm.lobby, "maps", tmp );
				snprintf( tmp, sizeof( tmp ), "%d", elo_n ? elo_sum / elo_n : mm.elo );
				cur = steam.GetLobbyData( steam.mm, mm.lobby, "elo" );
				if( !cur || strcmp( cur, tmp ))
					steam.SetLobbyData( steam.mm, mm.lobby, "elo", tmp );
			}
			const char *phase = steam.GetLobbyData( steam.mm, mm.lobby, "phase" );
			const char *cid = steam.GetLobbyData( steam.mm, mm.lobby, "confirm" );
			int confirming = phase && !strcmp( phase, "confirm" );

			if( n >= mm.size )
			{
				if( !confirming || strcmp( cid ? cid : "", mm.owner_confirm ))
				{
					/* lobby full: open a confirmation round (also when we inherited
					   the ownership in the middle of someone else's round) */
					snprintf( mm.owner_confirm, sizeof( mm.owner_confirm ), "%u", fastrand32( ));
					mm.owner_confirm_at = GetTickCount( );
					steam.SetLobbyJoinable( steam.mm, mm.lobby, 0 );
					steam.SetLobbyData( steam.mm, mm.lobby, "confirm", mm.owner_confirm );
					steam.SetLobbyData( steam.mm, mm.lobby, "phase", "confirm" );
					Log( "mm: lobby full, confirmation round %s", mm.owner_confirm );
				}
				else
				{
					int acc = 0;
					for( int i = 0; i < n; i++ )
					{
						const char *a = steam.GetLobbyMemberData( steam.mm, mm.lobby, steam.GetLobbyMemberByIndex( steam.mm, mm.lobby, i ), "accept" );
						if( a && !strcmp( a, mm.owner_confirm ))
							acc++;
					}
					if( acc >= n )
					{
						Log( "mm: everyone accepted" );
						MM_Elect( );
					}
					else if( GetTickCount( ) - mm.owner_confirm_at > ( MM_CONFIRM_SECONDS + 3 ) * 1000 )
					{
						/* players who didn't answer leave by themselves (auto-decline) */
						Log( "mm: confirmation timed out (%d/%d accepted), back to searching", acc, n );
						steam.SetLobbyData( steam.mm, mm.lobby, "phase", "" );
						steam.SetLobbyJoinable( steam.mm, mm.lobby, 1 );
						mm.owner_confirm[0] = 0;
					}
				}
			}
			else if( confirming )
			{
				/* someone declined or left during the confirmation */
				Log( "mm: a player left during the confirmation, back to searching" );
				steam.SetLobbyData( steam.mm, mm.lobby, "phase", "" );
				steam.SetLobbyJoinable( steam.mm, mm.lobby, 1 );
				mm.owner_confirm[0] = 0;
			}
			else if( !mm.follow && n == ( Party_Size( ) > 1 && Party_IsLeader( ) ? Party_Size( ) : 1 ))
			{
				MM_Rescan( );
				if( mm.state != MM_LOBBY )
					break; /* moving to another lobby */
			}
		}

		/* host reputation we know about the players of this lobby */
		if( GetTickCount( ) - mm.last_rep > 3000 )
		{
			char reps[512] = "";
			mm.last_rep = GetTickCount( );
			for( int i = 0; i < n; i++ )
			{
				uint64_t mid = steam.GetLobbyMemberByIndex( steam.mm, mm.lobby, i );
				int pen = Rep_Get( mid );
				if( pen > 0 )
				{
					size_t l = strlen( reps );
					snprintf( reps + l, sizeof( reps ) - l, "%s%llu:%d", l ? "," : "", (unsigned long long)mid, pen );
				}
			}
			const char *cur = steam.GetLobbyMemberData( steam.mm, mm.lobby, me, "rep" );
			if( !cur || strcmp( cur, reps ))
				steam.SetLobbyMemberData( steam.mm, mm.lobby, "rep", reps );
		}

		/* every member: answer the confirmation round */
		{
			const char *phase = steam.GetLobbyData( steam.mm, mm.lobby, "phase" );
			const char *cid = steam.GetLobbyData( steam.mm, mm.lobby, "confirm" );
			if( phase && !strcmp( phase, "confirm" ) && cid && *cid )
			{
				if( strcmp( cid, mm.seen_confirm ))
				{
					strncpy( mm.seen_confirm, cid, sizeof( mm.seen_confirm ) - 1 );
					mm.confirm_seen_at = GetTickCount( );
					mm.accepted = 0;
					Log( "mm: match ready, waiting for confirmation (round %s)", cid );
				}
				int left = MM_CONFIRM_SECONDS - (int)(( GetTickCount( ) - mm.confirm_seen_at ) / 1000 );
				if( left < 0 && !mm.accepted )
				{
					Log( "mm: confirmation not answered in time, leaving" );
					MM_Leave( );
					mm.last_line[0] = 0;
					MM_Send( s, "idle timeout" );
					break;
				}
				int acc = 0;
				for( int i = 0; i < n; i++ )
				{
					const char *a = steam.GetLobbyMemberData( steam.mm, mm.lobby, steam.GetLobbyMemberByIndex( steam.mm, mm.lobby, i ), "accept" );
					if( a && !strcmp( a, cid ))
						acc++;
				}
				MM_Send( s, "confirm %d %d %d %d", left < 0 ? 0 : left, acc, n, mm.accepted );
				break;
			}
			mm.seen_confirm[0] = 0;
		}

		MM_Send( s, "searching %d %d %d", n, mm.size,
			owner == me ? 0 : MM_PingTo( steam.GetLobbyMemberData( steam.mm, mm.lobby, owner, "loc" )));
		break;
	}
	default:
		break;
	}
}

static void Relay_Ident( netident_t *id, uint64_t steamid )
{
	steam.IdentClear( id );
	steam.IdentSetSteamID64( id, steamid );
}

static void Relay_SendTo( uint64_t to, const void *data, uint32_t len, int channel )
{
	netident_t id;
	Relay_Ident( &id, to );
	int res = steam.SendMessageToUser( steam.msgs, &id, data, len, RELAY_SEND_FLAGS, channel );
	if( res != 1 /* k_EResultOK */ && relay.send_errors++ < 20 )
		Log( "relay: SendMessageToUser(%llu) failed, EResult %d", (unsigned long long)to, res );
}

static void __cdecl Relay_SessionFailed( void *info )
{
	/* SteamNetworkingMessagesSessionFailed_t starts with SteamNetConnectionInfo_t,
	   which starts with the remote identity */
	Log( "relay: session with %llu failed (see steamnet lines above)", (unsigned long long)steam.IdentGetSteamID64( info ));
}

static void __cdecl Relay_DebugOutput( int type, const char *msg )
{
	Log( "steamnet[%d]: %s", type, msg );
}

static int MM_IsLobbyMember( uint64_t id )
{
	int n = steam.GetNumLobbyMembers( steam.mm, mm.lobby );
	for( int i = 0; i < n; i++ )
		if( steam.GetLobbyMemberByIndex( steam.mm, mm.lobby, i ) == id )
			return 1;
	return 0;
}

static void __cdecl Relay_SessionRequest( void *req )
{
	/* SteamNetworkingMessagesSessionRequest_t starts with the remote identity */
	uint64_t id = steam.IdentGetSteamID64( req );
	if( mm.lobby && ( MM_IsLobbyMember( id ) || MM_TeamOf( id )))
	{
		steam.AcceptSession( steam.msgs, req );
		Log( "relay: accepted session from %llu", (unsigned long long)id );
	}
	else Log( "relay: refused session from %llu (not in lobby)", (unsigned long long)id );
}

static SOCKET Relay_UdpSocket( void )
{
	SOCKET sk = socket( AF_INET, SOCK_DGRAM, IPPROTO_UDP );
	struct sockaddr_in a = { 0 };
	u_long nb = 1;
	a.sin_family = AF_INET;
	a.sin_addr.s_addr = htonl( INADDR_LOOPBACK );
	a.sin_port = 0;
	if( sk == INVALID_SOCKET )
		return sk;
	if( bind( sk, (struct sockaddr *)&a, sizeof( a )) == SOCKET_ERROR )
	{
		closesocket( sk );
		return INVALID_SOCKET;
	}
	ioctlsocket( sk, FIONBIO, &nb );
	{
		/* a disconnected local peer must not break recvfrom with WSAECONNRESET */
		BOOL off = FALSE;
		DWORD ret;
		WSAIoctl( sk, _WSAIOW( IOC_VENDOR, 12 ) /* SIO_UDP_CONNRESET */, &off, sizeof( off ), NULL, 0, &ret, NULL, NULL );
	}
	return sk;
}

static int Relay_SocketPort( SOCKET sk )
{
	struct sockaddr_in a;
	int len = sizeof( a );
	getsockname( sk, (struct sockaddr *)&a, &len );
	return ntohs( a.sin_port );
}

static void Relay_Stop( void )
{
	if( !relay.active )
		return;
	if( relay.proxy != INVALID_SOCKET && relay.proxy ) closesocket( relay.proxy );
	for( int i = 0; i < relay.npeers; i++ )
	{
		netident_t id;
		closesocket( relay.peers[i].s );
		Relay_Ident( &id, relay.peers[i].id );
		steam.CloseSession( steam.msgs, &id );
	}
	if( !relay.is_host && mm.host )
	{
		netident_t id;
		Relay_Ident( &id, mm.host );
		steam.CloseSession( steam.msgs, &id );
	}
	Log( "relay: stopped (sent %llu B, received %llu B)", relay.up, relay.down );
	memset( &relay, 0, sizeof( relay ));
}

static void Relay_Start( int is_host )
{
	memset( &relay, 0, sizeof( relay ));
	if( !steam.msgs || !steam.SendMessageToUser )
	{
		MM_Send( NULL, "error Steam relay unavailable" );
		return;
	}
	relay.active = 1;
	relay.is_host = is_host;
	relay.proxy = INVALID_SOCKET;
	relay.last_stats = GetTickCount( );

	if( !is_host )
	{
		relay.proxy = Relay_UdpSocket( );
		if( relay.proxy == INVALID_SOCKET )
		{
			MM_Send( NULL, "error could not open the local relay port" );
			relay.active = 0;
			return;
		}
		/* open the session towards the host right away (repeated in Relay_Pump
		   until the host answers) */
		const char hello = 0;
		Relay_SendTo( mm.host, &hello, 1, 1 );
		relay.last_hello = GetTickCount( );
		Log( "relay: client proxy on 127.0.0.1:%d, waiting for the host", Relay_SocketPort( relay.proxy ));
	}
	else
	{
		int team = MM_TeamOf( steam.GetSteamID( steam.user ));
		Log( "relay: host mode, waiting for the local server" );
		if( team )
		{
			mm.last_line[0] = 0;
			MM_Send( NULL, "assign self %d", team );
		}
	}
}

/* host: the listen server is up on 127.0.0.1:port */
static void Relay_Serve( int port )
{
	if( !relay.active || !relay.is_host )
		return;
	relay.server.sin_family = AF_INET;
	relay.server.sin_addr.s_addr = htonl( INADDR_LOOPBACK );
	relay.server.sin_port = htons( (u_short)port );
	relay.serving = 1;

	/* open a session from our side with every player: sending to a peer
	   implicitly accepts its session, whatever the timing of its requests */
	{
		uint64_t me = steam.GetSteamID( steam.user );
		int n = steam.GetNumLobbyMembers( steam.mm, mm.lobby );
		const char hello = 0;
		for( int i = 0; i < n; i++ )
		{
			uint64_t id = steam.GetLobbyMemberByIndex( steam.mm, mm.lobby, i );
			if( id != me )
				Relay_SendTo( id, &hello, 1, 1 );
		}
	}
	steam.SetLobbyData( steam.mm, mm.lobby, "ready", "1" );
	Log( "relay: serving local server 127.0.0.1:%d", port );
}

/* team (1 = T, 2 = CT) of a player in the lobby "teams" list, 0 if unknown */
static int MM_TeamOf( uint64_t id )
{
	const char *t = steam.GetLobbyData( steam.mm, mm.lobby, "teams" );
	char key[32];
	snprintf( key, sizeof( key ), "%llu:", (unsigned long long)id );
	const char *p = t ? strstr( t, key ) : NULL;
	return p ? atoi( p + strlen( key )) : 0;
}

static SOCKET Relay_PeerSocket( uint64_t id )
{
	for( int i = 0; i < relay.npeers; i++ )
		if( relay.peers[i].id == id )
			return relay.peers[i].s;
	if( relay.npeers >= RELAY_MAX_PEERS || !( MM_IsLobbyMember( id ) || MM_TeamOf( id )))
		return INVALID_SOCKET;
	SOCKET sk = Relay_UdpSocket( );
	if( sk == INVALID_SOCKET )
		return sk;
	relay.peers[relay.npeers].id = id;
	relay.peers[relay.npeers].s = sk;
	relay.npeers++;
	Log( "relay: player %llu -> local port %d", (unsigned long long)id, Relay_SocketPort( sk ));
	{
		int team = MM_TeamOf( id );
		if( team )
		{
			mm.last_line[0] = 0;
			MM_Send( NULL, "assign 127.0.0.1:%d %d", Relay_SocketPort( sk ), team );
		}
	}
	return sk;
}

static void Relay_Pump( void )
{
	static uint8_t buf[65536];
	void *msgs[64];
	int n;

	if( !relay.active )
		return;

	/* control channel: hello packets open the sessions both ways */
	while(( n = steam.ReceiveMessages( steam.msgs, 1, msgs, 64 )) > 0 )
	{
		for( int i = 0; i < n; i++ )
		{
			netmsg_t *m = msgs[i];
			uint64_t from = steam.IdentGetSteamID64( &m->peer );
			if( relay.is_host )
			{
				if( MM_IsLobbyMember( from ))
				{
					const char hello = 1;
					Relay_SendTo( from, &hello, 1, 1 );
				}
			}
			else if( from == mm.host && !relay.got_from_host )
			{
				relay.got_from_host = 1;
				Log( "relay: host reachable through Steam" );
			}
			steam.MessageRelease( m );
		}
	}

	if( !relay.is_host && !relay.got_from_host && GetTickCount( ) - relay.last_hello > 2000 )
	{
		const char hello = 0;
		relay.last_hello = GetTickCount( );
		Relay_SendTo( mm.host, &hello, 1, 1 );
	}

	/* Steam -> local */
	while(( n = steam.ReceiveMessages( steam.msgs, 0, msgs, 64 )) > 0 )
	{
		for( int i = 0; i < n; i++ )
		{
			netmsg_t *m = msgs[i];
			uint64_t from = steam.IdentGetSteamID64( &m->peer );

			if( relay.is_host )
			{
				if( relay.serving )
				{
					SOCKET sk = Relay_PeerSocket( from );
					if( sk != INVALID_SOCKET )
						sendto( sk, m->data, m->size, 0, (struct sockaddr *)&relay.server, sizeof( relay.server ));
				}
			}
			else if( from == mm.host && ( relay.got_from_host = 1 ) && relay.have_game )
				sendto( relay.proxy, m->data, m->size, 0, (struct sockaddr *)&relay.game, sizeof( relay.game ));

			relay.down += m->size;
			steam.MessageRelease( m );
		}
	}

	/* local -> Steam */
	if( relay.is_host )
	{
		for( int p = 0; p < relay.npeers; p++ )
		{
			int len;
			while(( len = recvfrom( relay.peers[p].s, (char *)buf, sizeof( buf ), 0, NULL, NULL )) > 0 )
			{
				Relay_SendTo( relay.peers[p].id, buf, (uint32_t)len, 0 );
				relay.up += len;
			}
		}
	}
	else
	{
		struct sockaddr_in from;
		int fl = sizeof( from ), len;
		while(( len = recvfrom( relay.proxy, (char *)buf, sizeof( buf ), 0, (struct sockaddr *)&from, &fl )) > 0 )
		{
			relay.game = from;
			relay.have_game = 1;
			Relay_SendTo( mm.host, buf, (uint32_t)len, 0 );
			relay.up += len;
			fl = sizeof( from );
		}

		/* tell the game to connect once the host's server is up */
		if( !relay.announced )
		{
			const char *ready = mm.lobby ? steam.GetLobbyData( steam.mm, mm.lobby, "ready" ) : NULL;
			if(( ready && !strcmp( ready, "1" )) || ( mm.rejoin && relay.got_from_host ))
			{
				relay.announced = 1;
				MM_Send( NULL, "relay 127.0.0.1:%d", Relay_SocketPort( relay.proxy ));
			}
		}
	}

	if( GetTickCount( ) - relay.last_stats > 30000 )
	{
		relay.last_stats = GetTickCount( );
		Log( "relay: %s, %d peer(s), sent %llu B, received %llu B%s", relay.is_host ? "host" : "client", relay.is_host ? relay.npeers : 1, relay.up, relay.down,
			!relay.is_host && !relay.got_from_host ? ", host NOT reached yet" : "" );
	}
}

/* CRC32 of the files that must be identical between players of a match:
   it is appended to the lobby version key, so only identical installs meet
   (and therefore only such an install can be elected host) */
static uint32_t MM_Crc32( uint32_t crc, const uint8_t *p, size_t n )
{
	crc = ~crc;
	while( n-- )
	{
		crc ^= *p++;
		for( int k = 0; k < 8; k++ )
			crc = ( crc >> 1 ) ^ ( 0xEDB88320U & ( 0U - ( crc & 1 )));
	}
	return ~crc;
}

static uint32_t MM_FilesHash( void )
{
	static const char *files[] = {
		"xash.dll", "cstrike\\cl_dlls\\client.dll", "cstrike\\dlls\\mp.dll",
		"cstrike\\mm_server.cfg", "cstrike\\mm_warmup.cfg",
		"cstrike\\maps\\de_dust2.bsp", "cstrike\\maps\\de_inferno.bsp", "cstrike\\maps\\de_nuke.bsp",
		"cstrike\\maps\\de_train.bsp", "cstrike\\maps\\de_cbble.bsp", "cstrike\\maps\\de_aztec.bsp",
	};
	char exe[MAX_PATH], dir[MAX_PATH], path[MAX_PATH * 2], *slash;
	static uint8_t buf[65536];
	uint32_t all = 0;

	GetModuleFileNameA( NULL, exe, sizeof( exe ));
	strcpy( dir, exe );
	if(( slash = strrchr( dir, '\\' ))) *slash = 0;

	for( size_t i = 0; i < sizeof( files ) / sizeof( files[0] ); i++ )
	{
		uint32_t crc = 0;
		size_t got;
		snprintf( path, sizeof( path ), "%s\\%s", dir, files[i] );
		FILE *f = fopen( path, "rb" );
		if( f )
		{
			while(( got = fread( buf, 1, sizeof( buf ), f )) > 0 )
				crc = MM_Crc32( crc, buf, got );
			fclose( f );
		}
		else crc = 0xFFFFFFFFU; /* missing */
		Log( "mm: version file %s crc %08x%s", files[i], crc, f ? "" : " (missing)" );
		all = MM_Crc32( all, (const uint8_t *)&crc, sizeof( crc ));
	}
	return all;
}

/* ELO from the signed match history (cstrike/ranked/history.txt, written by
   client.dll): the value sent by the game is not trusted */
static int MM_VerifiedElo( void )
{
	char exe[MAX_PATH], path[MAX_PATH * 2], line[512], *slash;
	int elo = 1000, prev_seq = 0, prev_after = 0, first = 1;

	GetModuleFileNameA( NULL, exe, sizeof( exe ));
	if(( slash = strrchr( exe, '\\' ))) *slash = 0;
	snprintf( path, sizeof( path ), "%s\\cstrike\\ranked\\history.txt", exe );
	FILE *f = fopen( path, "r" );
	if( !f )
		return elo;
	while( fgets( line, sizeof( line ), f ))
	{
		int seq, before, after, my, en, k, d;
		long long t;
		char map[64], side[8], res;
		line[strcspn( line, "\r\n" )] = 0;
		if( !line[0] )
			continue;
		if( !rsig_check( line ) || sscanf( line, "v2|%d|%lld|%63[^|]|%c|%d|%d|%d|%d|%7[^|]|%d|%d|", &seq, &t, map, &res, &my, &en, &k, &d, side, &before, &after ) != 11
			|| ( !first && ( seq != prev_seq + 1 || before != prev_after )))
		{
			Log( "mm: match history invalid from line %d on, ignored", prev_seq + 1 );
			break;
		}
		first = 0;
		prev_seq = seq;
		prev_after = after;
		elo = after;
	}
	fclose( f );
	return elo;
}

static result_t MM_Command( session_t *s, const char *cmd, char *rest )
{
	if( !strcmp( cmd, "sb_mm_accept" ))
	{
		if( mm.state == MM_LOBBY && mm.seen_confirm[0] )
		{
			steam.SetLobbyMemberData( steam.mm, mm.lobby, "accept", mm.seen_confirm );
			mm.accepted = 1;
			Log( "mm: accepted round %s", mm.seen_confirm );
		}
		return RES_CONTINUE;
	}

	if( !strcmp( cmd, "sb_mm_decline" ))
	{
		Log( "mm: declined" );
		MM_Leave( );
		mm.last_line[0] = 0;
		MM_Send( s, "idle declined" );
		return RES_CONTINUE;
	}

	if( !strcmp( cmd, "sb_mm_cancel" ))
	{
		if( Party_IsLeader( ))
		{
			Party_Publish( "search", "0" );
			Party_Publish( "mm_lobby", "" );
		}
		MM_Leave( );
		mm.last_line[0] = 0;
		MM_Send( s, "idle" );
		return RES_CONTINUE;
	}

	/* sb_mm_find */
	if( !steam.mm || !steam.RequestLobbyList )
	{
		MM_Send( s, "error matchmaking unavailable" );
		return RES_CONTINUE;
	}
	if( Party_Size( ) > 1 && !Party_IsLeader( ))
	{
		MM_Send( s, "error the party leader starts the search" );
		return RES_CONTINUE;
	}
	MM_Leave( );
	memset( mm.version, 0, sizeof( mm.version ));
	mm.mapmask = 1;
	mm.elo = 1000;
	if( sscanf( rest, "%63s %d %d %d %d", mm.version, &mm.size, &mm.maxping, &mm.mapmask, &mm.elo ) < 3 || mm.size < 1 || mm.size > MM_MAXPLAYERS )
	{
		MM_Send( s, "error bad sb_mm_find arguments" );
		return RES_CONTINUE;
	}
	{
		size_t l = strlen( mm.version );
		snprintf( mm.version + l, sizeof( mm.version ) - l, "-%08x", MM_FilesHash( ));
	}
	if( !mm.mapmask ) mm.mapmask = 1;
	mm.elo = MM_VerifiedElo( );
	if( Party_Size( ) > 1 )
	{
		/* the party searches with the leader's settings and its average ELO */
		char tmp[32];
		int sum = 0, cnt = 0, np = steam.GetNumLobbyMembers( steam.mm, party.lobby );
		for( int i = 0; i < np; i++ )
		{
			const char *e = steam.GetLobbyMemberData( steam.mm, party.lobby, steam.GetLobbyMemberByIndex( steam.mm, party.lobby, i ), "elo" );
			if( e && *e ) { sum += atoi( e ); cnt++; }
		}
		if( cnt ) mm.elo = sum / cnt;
		Party_Publish( "ver", mm.version );
		snprintf( tmp, sizeof( tmp ), "%d", mm.size ); Party_Publish( "size", tmp );
		snprintf( tmp, sizeof( tmp ), "%d", mm.maxping ); Party_Publish( "maxping", tmp );
		snprintf( tmp, sizeof( tmp ), "%d", mm.mapmask ); Party_Publish( "maps", tmp );
		Party_Publish( "mm_lobby", "" );
		Party_Publish( "search", "1" );
	}
	Log( "mm: find version=%s size=%d maxping=%d maps=%d elo=%d", mm.version, mm.size, mm.maxping, mm.mapmask, mm.elo );
	mm.start = GetTickCount( );
	mm.last_line[0] = 0;
	mm.state = MM_RELAY;
	return RES_CONTINUE;
}

/* ===================== party (cstest) =====================
 A party is a Steam lobby (AppID 480, invisible, 5 players) holding friends
 who search together. Everything is polled (no Steam callbacks):
 - presence: rich presence "cstest" so friends running the game are listed;
 - invite: the leader sets lobby data inv_<steamid>=1; the invited player's
   helper searches lobbies carrying its own key every 4 s and the menu shows
   the invite; accepting joins the party lobby;
 - search: the leader publishes the settings, "search" and the match lobby
   ("mm_lobby") it is in; the members join that lobby (see MM_Frame), are
   tagged with the party id and drafted into the same team.
 Lines to the game: friends <id:name,...> | party <leader> <me-leader> <n> <id:name,...> | party none
                    pinvite <lobby> <leader name> | pinvite none */
static int Party_Size( void )
{
	return party.state == P_IN && party.lobby ? steam.GetNumLobbyMembers( steam.mm, party.lobby ) : 0;
}

static int Party_IsLeader( void )
{
	return party.state == P_IN && party.lobby && steam.GetLobbyOwner( steam.mm, party.lobby ) == steam.GetSteamID( steam.user );
}

static void Party_Publish( const char *key, const char *value )
{
	if( Party_IsLeader( ))
		steam.SetLobbyData( steam.mm, party.lobby, key, value );
}

static void Party_Line( char *last, size_t lastsize, const char *line )
{
	if( !strcmp( last, line ))
		return;
	snprintf( last, lastsize, "%s", line );
	printf( "%s\n", line );
	fflush( stdout );
}

static void Party_CleanName( char *dst, size_t size, const char *src )
{
	size_t i = 0;
	for( ; src && *src && i + 1 < size; src++ )
		dst[i++] = ( *src == ',' || *src == ':' || *src == '|' || *src == '\n' ) ? ' ' : *src;
	dst[i] = 0;
	if( !i ) snprintf( dst, size, "?" );
}

static void Party_Enter( uint64_t lobby )
{
	char tmp[32];
	party.lobby = lobby;
	party.state = P_IN;
	snprintf( tmp, sizeof( tmp ), "%d", MM_VerifiedElo( ));
	steam.SetLobbyMemberData( steam.mm, lobby, "elo", tmp );
	Log( "party: in party lobby %llu (%s)", (unsigned long long)lobby, Party_IsLeader( ) ? "leader" : "member" );
}

static void Party_Leave( void )
{
	if( party.lobby )
	{
		if( Party_IsLeader( ))
			Party_Publish( "search", "0" );
		steam.LeaveLobby( steam.mm, party.lobby );
		Log( "party: left party lobby %llu", (unsigned long long)party.lobby );
	}
	party.lobby = 0;
	party.state = P_NONE;
}

static int Party_CallResult( uint64_t call, void *out, int size, int cb )
{
	uint8_t failed = 0;
	if( !steam.IsAPICallCompleted( steam.utils, call, &failed ))
		return failed ? -1 : 0;
	if( failed || !steam.GetAPICallResult( steam.utils, call, out, size, cb, &failed ) || failed )
		return -1;
	return 1;
}

static void Party_Invite( const char *who )
{
	char key[48];
	if( party.state == P_NONE )
	{
		/* create our party first, the invite is sent once it exists */
		snprintf( party.pending_invite, sizeof( party.pending_invite ), "%s", who );
		party.call = steam.CreateLobby( steam.mm, LOBBY_INVISIBLE, 5 );
		party.state = P_CREATE;
		return;
	}
	if( !Party_IsLeader( ) || Party_Size( ) >= 5 )
		return;
	snprintf( key, sizeof( key ), "inv_%s", who );
	steam.SetLobbyData( steam.mm, party.lobby, key, "1" );
	Log( "party: invited %s", who );
}

static void Party_Command( const char *line )
{
	if( !strncmp( line, "pinvite ", 8 ))
		Party_Invite( line + 8 );
	else if( !strncmp( line, "paccept ", 8 ))
	{
		uint64_t lobby = strtoull( line + 8, NULL, 10 );
		if( !lobby )
			return;
		if( mm.state != MM_IDLE )
			MM_Leave( );
		Party_Leave( );
		party.call = steam.JoinLobby( steam.mm, lobby );
		party.state = P_JOIN;
		party.offered = 0;
		party.last_invite_line[0] = 0;
		Party_Line( party.last_invite_line, sizeof( party.last_invite_line ), "pinvite none" );
	}
	else if( !strncmp( line, "pdecline ", 9 ))
	{
		uint64_t lobby = strtoull( line + 9, NULL, 10 );
		if( party.nignored < 16 )
			party.ignored[party.nignored++] = lobby;
		party.offered = 0;
		Party_Line( party.last_invite_line, sizeof( party.last_invite_line ), "pinvite none" );
	}
	else if( !strcmp( line, "pleave" ))
	{
		if( mm.follow )
			MM_Leave( );
		Party_Leave( );
	}
}

/* ===================== friends list of the menu (CS:OPS) =====================
 Every 5 s the helper writes <game>\<gamedir>\steam_friends.lst: "me|<steamid64>|<name>", then
 one online friend per line, CS:OPS players first:
     <steamid64>|<kind>|<state>|<server ip:port or ->|<name>
 kind: o = running CS:OPS, c = in Counter-Strike (Steam), g = in another game, s = online
 state: Steam persona state (1 online, 2 busy, 3 away, 4 snooze...)
 server: where the friend plays, when it can be joined: rich presence "cstest_srv" published by
 CS:OPS ("where" from the game), else the server Steam shows for Counter-Strike.
 Avatars of the listed friends are saved like the scoreboard ones (avatars\<steamid64>.tga). */
#pragma pack( push, 8 )
typedef struct { uint64_t game; uint32_t ip; uint16_t port, qport; uint64_t lobby; } friendgame_t;
#pragma pack( pop )

static int Avatar_Fresh( uint64_t id );
static int Avatar_Save( uint64_t id, int img );
static void Avatar_Path( uint64_t id, char *out, size_t len, int dironly );

static char fl_last[8192];
static DWORD fl_tick;

static void Friends_Write( void )
{
	if( !steam.GetFriendCount || GetTickCount( ) - fl_tick < 5000 )
		return;
	fl_tick = GetTickCount( );

	char buf[8192], rows[4][4096];
	int rl[4] = { 0, 0, 0, 0 }, saved = 0, total = 0;
	const int nf = steam.GetFriendCount( steam.friends, 4 /* immediate */ );
	for( int i = 0; i < nf && total < 64; i++ )
	{
		const uint64_t id = steam.GetFriendByIndex( steam.friends, i, 4 );
		const int st = steam.GetFriendPersonaState( steam.friends, id );
		if( !st )
			continue; /* offline */
		const char *rp = steam.GetFriendRichPresence ? steam.GetFriendRichPresence( steam.friends, id, "cstest" ) : NULL;
		friendgame_t g;
		memset( &g, 0, sizeof( g ));
		const int ingame = steam.GetFriendGamePlayed && steam.GetFriendGamePlayed( steam.friends, id, &g ) && g.game;
		int kind = 3; /* online */
		char srv[48] = "-";
		if( rp && *rp )
		{
			kind = 0;
			const char *w = steam.GetFriendRichPresence( steam.friends, id, "cstest_srv" );
			if( w && *w && strlen( w ) < sizeof( srv ))
				snprintf( srv, sizeof( srv ), "%s", w );
		}
		else if( ingame && ( g.game & 0xFFFFFF ) == 10 )
			kind = 1;
		else if( ingame )
			kind = 2;
		if(( kind == 1 || ( kind == 0 && srv[0] == '-' )) && ingame && g.ip && g.port && ( g.ip >> 24 ) != 127 )
			snprintf( srv, sizeof( srv ), "%u.%u.%u.%u:%u", g.ip >> 24, ( g.ip >> 16 ) & 255, ( g.ip >> 8 ) & 255, g.ip & 255, g.port );
		char clean[64];
		Party_CleanName( clean, sizeof( clean ), steam.GetFriendPersonaName( steam.friends, id ));
		for( char *c = clean; *c; c++ ) if( *c == '|' ) *c = ' ';
		if( rl[kind] < (int)sizeof( rows[0] ) - 160 )
			rl[kind] += snprintf( rows[kind] + rl[kind], sizeof( rows[0] ) - rl[kind], "%llu|%c|%d|%s|%s\n",
				(unsigned long long)id, "ocgs"[kind], st, srv, clean );
		total++;
		/* avatar for the list (a few per pass, Steam has the friends' ones in its cache) */
		if( saved < 3 && steam.GetMediumFriendAvatar && steam.GetImageRGBA && !Avatar_Fresh( id ))
		{
			const int img = steam.GetMediumFriendAvatar( steam.friends, id );
			if( img > 0 && Avatar_Save( id, img ))
				saved++;
		}
	}
	int l = 0;
	{
		/* first line: ourselves (the menu shows our avatar and finds us in the party) */
		const uint64_t me = steam.GetSteamID( steam.user );
		char clean[64];
		Party_CleanName( clean, sizeof( clean ), steam.GetFriendPersonaName( steam.friends, me ));
		for( char *c = clean; *c; c++ ) if( *c == '|' ) *c = ' ';
		l = snprintf( buf, sizeof( buf ), "me|%llu|%s\n", (unsigned long long)me, clean );
		if( saved < 3 && steam.GetMediumFriendAvatar && steam.GetImageRGBA && !Avatar_Fresh( me ))
		{
			const int img = steam.GetMediumFriendAvatar( steam.friends, me );
			if( img > 0 ) Avatar_Save( me, img );
		}
	}
	for( int k = 0; k < 4; k++ )
	{
		memcpy( buf + l, rows[k], rl[k] );
		l += rl[k];
	}
	buf[l] = 0;
	if( !strcmp( buf, fl_last ))
		return;
	snprintf( fl_last, sizeof( fl_last ), "%s", buf );

	char dir[MAX_PATH], path[MAX_PATH], tmp[MAX_PATH + 8], *slash;
	Avatar_Path( 0, dir, sizeof( dir ), 1 ); /* <game>\<gamedir>\avatars */
	if(( slash = strrchr( dir, '\\' ))) *slash = 0;
	snprintf( path, sizeof( path ), "%s\\steam_friends.lst", dir );
	snprintf( tmp, sizeof( tmp ), "%s.part", path );
	FILE *f = fopen( tmp, "wb" );
	if( !f )
		return;
	fwrite( buf, 1, l, f );
	fclose( f );
	MoveFileExA( tmp, path, MOVEFILE_REPLACE_EXISTING );
}

static void Party_Frame( void )
{
	const uint64_t me = steam.GetSteamID( steam.user );
	char line[600];

	Friends_Write( );

	/* CS:OPS: the group follows its leader on public servers: the leader publishes its server
	   ("srv" of the party lobby), the members connect to it once ("follow" to the game) */
	if( party.state == P_IN && party.lobby )
	{
		const char *srv = steam.GetLobbyData( steam.mm, party.lobby, "srv" );
		if( !srv ) srv = "";
		if( Party_IsLeader( ))
		{
			if( strcmp( srv, party.where ))
				steam.SetLobbyData( steam.mm, party.lobby, "srv", party.where );
		}
		else if( !*srv )
			party.followed[0] = 0;
		else if( strcmp( srv, party.where ) && strcmp( srv, party.followed ) && mm.state == MM_IDLE )
		{
			snprintf( party.followed, sizeof( party.followed ), "%s", srv );
			printf( "follow %s\n", srv );
			fflush( stdout );
			Log( "party: following the leader to %s", srv );
		}
	}

	/* party lobby creation / join */
	if( party.state == P_CREATE )
	{
		lobbycreated_t r;
		int st = Party_CallResult( party.call, &r, sizeof( r ), CB_LOBBY_CREATED );
		if( st != 0 )
		{
			if( st > 0 && r.result == 1 )
			{
				const char *name = steam.GetFriendPersonaName( steam.friends, me );
				char clean[64];
				Party_CleanName( clean, sizeof( clean ), name );
				Party_Enter( r.lobby );
				steam.SetLobbyData( steam.mm, r.lobby, "cstest_party", "1" );
				steam.SetLobbyData( steam.mm, r.lobby, "leader_name", clean );
				if( party.pending_invite[0] )
					Party_Invite( party.pending_invite );
			}
			else party.state = P_NONE;
			party.pending_invite[0] = 0;
		}
	}
	else if( party.state == P_JOIN )
	{
		lobbyenter_t r;
		int st = Party_CallResult( party.call, &r, sizeof( r ), CB_LOBBY_ENTER );
		if( st != 0 )
		{
			if( st > 0 && r.response == ROOM_ENTER_OK )
				Party_Enter( r.lobby );
			else
			{
				Log( "party: could not join the party" );
				party.state = P_NONE;
			}
		}
	}

	if( party.state == P_IN )
	{
		int n = steam.GetNumLobbyMembers( steam.mm, party.lobby );
		uint64_t leader = steam.GetLobbyOwner( steam.mm, party.lobby );

		/* the leader clears the invites of players who joined */
		if( leader == me )
			for( int i = 0; i < n; i++ )
			{
				char key[48];
				snprintf( key, sizeof( key ), "inv_%llu", (unsigned long long)steam.GetLobbyMemberByIndex( steam.mm, party.lobby, i ));
				const char *v = steam.GetLobbyData( steam.mm, party.lobby, key );
				if( v && *v )
					steam.DeleteLobbyData( steam.mm, party.lobby, key );
			}

		/* member: start following a new search of the leader */
		if( leader != me && mm.state == MM_IDLE )
		{
			const char *search = steam.GetLobbyData( steam.mm, party.lobby, "search" );
			const char *target = steam.GetLobbyData( steam.mm, party.lobby, "mm_lobby" );
			if( search && !strcmp( search, "1" ) && !( target && *target && !strcmp( target, mm.followed )))
			{
				const char *v = steam.GetLobbyData( steam.mm, party.lobby, "ver" );
				snprintf( mm.version, sizeof( mm.version ), "%s", v ? v : "" );
				mm.size = atoi( steam.GetLobbyData( steam.mm, party.lobby, "size" ));
				mm.maxping = atoi( steam.GetLobbyData( steam.mm, party.lobby, "maxping" ));
				mm.mapmask = atoi( steam.GetLobbyData( steam.mm, party.lobby, "maps" ));
				if( mm.size < 1 ) mm.size = 10;
				if( mm.maxping < 10 ) mm.maxping = 50;
				if( !mm.mapmask ) mm.mapmask = 1;
				mm.elo = MM_VerifiedElo( );
				mm.follow = 1;
				mm.start = GetTickCount( );
				mm.last_line[0] = 0;
				mm.state = MM_RELAY;
				Log( "party: following the leader's search (size %d, maps %d)", mm.size, mm.mapmask );
			}
		}

		/* party line */
		int l = snprintf( line, sizeof( line ), "party %llu %d %d ", (unsigned long long)leader, leader == me, n );
		for( int i = 0; i < n && l < (int)sizeof( line ) - 80; i++ )
		{
			uint64_t id = steam.GetLobbyMemberByIndex( steam.mm, party.lobby, i );
			char clean[48];
			Party_CleanName( clean, sizeof( clean ), steam.GetFriendPersonaName( steam.friends, id ));
			l += snprintf( line + l, sizeof( line ) - l, "%s%llu:%s", i ? "," : "", (unsigned long long)id, clean );
		}
		Party_Line( party.last_party_line, sizeof( party.last_party_line ), line );
	}
	else if( party.state == P_NONE )
		Party_Line( party.last_party_line, sizeof( party.last_party_line ), "party none" );

	/* friends running the game (rich presence), every 5 s */
	if( GetTickCount( ) - party.last_friends > 5000 && steam.GetFriendCount )
	{
		int l = snprintf( line, sizeof( line ), "friends " ), count = 0;
		const int refresh = GetTickCount( ) - party.last_rp_request > 30000;
		party.last_friends = GetTickCount( );
		if( refresh ) party.last_rp_request = GetTickCount( );
		int nf = steam.GetFriendCount( steam.friends, 4 /* immediate */ );
		for( int i = 0; i < nf && count < 10 && l < (int)sizeof( line ) - 80; i++ )
		{
			uint64_t id = steam.GetFriendByIndex( steam.friends, i, 4 );
			if( !steam.GetFriendPersonaState( steam.friends, id ))
				continue; /* offline */
			if( refresh && steam.RequestFriendRichPresence )
				steam.RequestFriendRichPresence( steam.friends, id ); /* refresh the cache */
			const char *rp = steam.GetFriendRichPresence( steam.friends, id, "cstest" );
			if( !rp || !*rp )
				continue; /* not running the game */
			char clean[48];
			Party_CleanName( clean, sizeof( clean ), steam.GetFriendPersonaName( steam.friends, id ));
			l += snprintf( line + l, sizeof( line ) - l, "%s%llu:%s", count ? "," : "", (unsigned long long)id, clean );
			count++;
		}
		Party_Line( party.last_friends_line, sizeof( party.last_friends_line ), line );
	}

	/* invites: lobbies carrying our key, every 4 s (not while searching lobbies) */
	if( party.invite_call )
	{
		lobbymatchlist_t r;
		int st = Party_CallResult( party.invite_call, &r, sizeof( r ), CB_LOBBY_MATCH );
		if( st != 0 )
		{
			party.invite_call = 0;
			uint64_t found = 0;
			for( uint32_t i = 0; st > 0 && i < r.count && !found; i++ )
			{
				uint64_t id = steam.GetLobbyByIndex( steam.mm, (int)i );
				int ignored = id == party.lobby;
				for( int k = 0; k < party.nignored; k++ )
					if( party.ignored[k] == id ) ignored = 1;
				if( !ignored )
					found = id;
			}
			if( found != party.offered )
			{
				party.offered = found;
				if( found )
				{
					const char *who = steam.GetLobbyData( steam.mm, found, "leader_name" );
					snprintf( line, sizeof( line ), "pinvite %llu %s", (unsigned long long)found, who && *who ? who : "?" );
				}
				else snprintf( line, sizeof( line ), "pinvite none" );
				Party_Line( party.last_invite_line, sizeof( party.last_invite_line ), line );
			}
		}
	}
	else if( GetTickCount( ) - party.last_invite_scan > 4000 && mm.state == MM_IDLE
		&& party.state != P_CREATE && party.state != P_JOIN && Party_Size( ) <= 1 )
	{
		char key[48];
		party.last_invite_scan = GetTickCount( );
		snprintf( key, sizeof( key ), "inv_%llu", (unsigned long long)me );
		steam.AddStringFilter( steam.mm, key, "1", 0 );
		steam.AddDistanceFilter( steam.mm, 3 /* worldwide */ );
		party.invite_call = steam.RequestLobbyList( steam.mm );
	}
}

/* ---- matchmaking helper process ----
 Steamworks binds one AppID per process: tickets for CS servers need AppID 10
 (Counter-Strike), but Valve does not enable lobbies for it: lobbies use AppID 480 (Spacewar).
 The ticket broker therefore starts "steam-broker.exe --mm-helper" (AppID 480)
 while searching, writes commands to its stdin and relays its stdout lines. */
static struct
{
	HANDLE proc, in_w, out_r;
	char buf[2048];
	int len;
} helper;

static int Helper_Start( void )
{
	SECURITY_ATTRIBUTES sa = { sizeof( sa ), NULL, TRUE };
	HANDLE in_r, out_w;
	char exe[MAX_PATH], cmdline[MAX_PATH + 32];
	STARTUPINFOA si = { 0 };
	PROCESS_INFORMATION pi;

	if( helper.proc )
		return 1;
	if( !CreatePipe( &in_r, &helper.in_w, &sa, 0 ))
		return 0;
	if( !CreatePipe( &helper.out_r, &out_w, &sa, 0 ))
	{
		CloseHandle( in_r ); CloseHandle( helper.in_w );
		return 0;
	}
	SetHandleInformation( helper.in_w, HANDLE_FLAG_INHERIT, 0 );
	SetHandleInformation( helper.out_r, HANDLE_FLAG_INHERIT, 0 );

	GetModuleFileNameA( NULL, exe, sizeof( exe ));
	snprintf( cmdline, sizeof( cmdline ), "\"%s\" --mm-helper", exe );
	si.cb = sizeof( si );
	si.dwFlags = STARTF_USESTDHANDLES;
	si.hStdInput = in_r;
	si.hStdOutput = out_w;
	si.hStdError = GetStdHandle( STD_ERROR_HANDLE );

	int ok = CreateProcessA( exe, cmdline, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi );
	CloseHandle( in_r );
	CloseHandle( out_w );
	if( !ok )
	{
		CloseHandle( helper.in_w ); CloseHandle( helper.out_r );
		memset( &helper, 0, sizeof( helper ));
		return 0;
	}
	CloseHandle( pi.hThread );
	helper.proc = pi.hProcess;
	helper.len = 0;
	Log( "mm helper started" );
	return 1;
}

static void Helper_Write( const char *line )
{
	DWORD w;
	if( helper.proc )
	{
		WriteFile( helper.in_w, line, (DWORD)strlen( line ), &w, NULL );
		WriteFile( helper.in_w, "\n", 1, &w, NULL );
	}
}

static void Helper_Stop( void )
{
	if( !helper.proc )
		return;
	Helper_Write( "quit" );
	if( WaitForSingleObject( helper.proc, 3000 ) != WAIT_OBJECT_0 )
		TerminateProcess( helper.proc, 1 );
	CloseHandle( helper.proc );
	CloseHandle( helper.in_w );
	CloseHandle( helper.out_r );
	memset( &helper, 0, sizeof( helper ));
	Log( "mm helper stopped" );
}

/* Steam shows friends the game started last: the matchmaking helper (AppID 480, Spacewar) is
   started before Counter-Strike (AppID 10) registers, so friends see Counter-Strike. Waits for the
   helper's Steam to be up (at most 3 s); without it Counter-Strike starts anyway. */
static void Helper_StartFirst( void )
{
	if( helper.proc || !Helper_Start( ))
		return;
	char name[64];
	snprintf( name, sizeof( name ), "Local\\csops_mm_ready_%lu", (unsigned long)GetProcessId( helper.proc ));
	HANDLE ev = CreateEventA( NULL, TRUE, FALSE, name );
	if( !ev )
		return;
	/* the helper may have been faster than us: it then found no event; Steam needs ~1 s anyway */
	DWORD r = WaitForSingleObject( ev, 3000 );
	CloseHandle( ev );
	Log( r == WAIT_OBJECT_0 ? "mm helper ready, registering the game after it" : "mm helper not ready after 3 s, going on" );
	Sleep( 200 ); /* a moment so Steam orders the two launches */
}

static void Helper_Poll( session_t *s )
{
	DWORD avail = 0, got = 0;

	if( !helper.proc )
		return;

	if( !PeekNamedPipe( helper.out_r, NULL, 0, NULL, &avail, NULL ))
	{
		const char *msg = "sb_mm\nerror matchmaking helper stopped (see steam-broker.log)";
		SendFrame( s->sock, msg, (uint16_t)strlen( msg ));
		CloseHandle( helper.proc );
		CloseHandle( helper.in_w );
		CloseHandle( helper.out_r );
		memset( &helper, 0, sizeof( helper ));
		return;
	}

	while( avail > 0 && helper.len < (int)sizeof( helper.buf ) - 1 )
	{
		DWORD want = sizeof( helper.buf ) - 1 - helper.len;
		if( want > avail ) want = avail;
		if( !ReadFile( helper.out_r, helper.buf + helper.len, want, &got, NULL ) || !got )
			break;
		helper.len += got;
		avail -= got;
	}

	char *nl;
	while(( nl = memchr( helper.buf, '\n', helper.len )))
	{
		char payload[600];
		int linelen = (int)( nl - helper.buf );
		if( linelen > 0 && helper.buf[linelen - 1] == '\r' ) linelen--;
		int n = snprintf( payload, sizeof( payload ), "sb_mm\n%.*s", linelen, helper.buf );
		SendFrame( s->sock, payload, (uint16_t)n );
		int consumed = (int)( nl - helper.buf ) + 1;
		memmove( helper.buf, helper.buf + consumed, helper.len - consumed );
		helper.len -= consumed;
	}
}

/* ----------------------------------------------------------------------- */
/* server browser: Steam's list of game servers (same list as the Steam     */
/* client's server browser). The UDP master gives a partial, rate-limited   */
/* list; ISteamMatchmakingServers queries Steam's backend for any AppID.    */
/* Lines sent to the game: "sl <ip:port>\t<ping>\t<players>\t<max>\t<bots>\t */
/* <password>\t<map>\t<name>", then "sldone <count>".                      */
/* ----------------------------------------------------------------------- */
#pragma pack( push, 8 )
typedef struct { char key[256]; char value[256]; } mmkv_t;
typedef struct
{
	uint16_t connPort, queryPort;
	uint32_t ip;
	int ping;
	uint8_t hadResponse, doNotRefresh;
	char gameDir[32];
	char map[32];
	char description[64];
	uint32_t appId;
	int players, maxPlayers, bots;
	uint8_t password, secure;
	uint32_t lastPlayed;
	int serverVersion;
	char name[64];
	char tags[128];
	uint64_t steamId;
} gsitem_t;
#pragma pack( pop )

typedef struct slresp_s slresp_t;
typedef struct
{
	void (__cdecl *Responded)( slresp_t *self, void *req, int server );
	void (__cdecl *Failed)( slresp_t *self, void *req, int server );
	void (__cdecl *Complete)( slresp_t *self, void *req, int response );
} slvtbl_t;
struct slresp_s { const slvtbl_t *vt; };

static void *sl_req;
static int sl_count;
static int sl_done;

static void SL_Clean( char *dst, size_t size, const char *src )
{
	size_t n = 0;
	for( ; *src && n + 1 < size; src++ )
	{
		unsigned char c = (unsigned char)*src;
		if( c < 32 || c == '\t' || c == '\\' || c == '"' )
			c = ' ';
		dst[n++] = (char)c;
	}
	dst[n] = 0;
}

static void __cdecl SL_Responded( slresp_t *self, void *req, int server )
{
	(void)self;
	gsitem_t *it = steam.GetServerDetails ? (gsitem_t *)steam.GetServerDetails( steam.servers, req, server ) : NULL;
	if( !it )
		return;
	char name[64], map[32];
	SL_Clean( name, sizeof( name ), it->name );
	SL_Clean( map, sizeof( map ), it->map );
	printf( "sl %u.%u.%u.%u:%u\t%d\t%d\t%d\t%d\t%d\t%s\t%s\n",
		( it->ip >> 24 ) & 255, ( it->ip >> 16 ) & 255, ( it->ip >> 8 ) & 255, it->ip & 255, it->connPort,
		it->ping, it->players, it->maxPlayers, it->bots, it->password ? 1 : 0, map, name );
	sl_count++;
	if(( sl_count & 31 ) == 0 )
		fflush( stdout );
}

static void __cdecl SL_Failed( slresp_t *self, void *req, int server ) { (void)self; (void)req; (void)server; }

static void __cdecl SL_Complete( slresp_t *self, void *req, int response )
{
	(void)self; (void)req;
	printf( "sldone %d\n", sl_count );
	fflush( stdout );
	Log( "server list: %d servers (response %d)", sl_count, response );
	sl_done = 1;
}

static const slvtbl_t sl_vtbl = { SL_Responded, SL_Failed, SL_Complete };
static slresp_t sl_resp = { &sl_vtbl };

/* ----------------------------------------------------------------------- */
/* favorite servers of the Steam account, for the server browser import:   */
/* "fav <ip:port>" lines for the game's AppID, then "favdone <count>".      */
/* Steam's API first; its file (userdata\<account>\7\remote\              */
/* serverbrowser_hist.vdf) when the API gives nothing.                      */
/* ----------------------------------------------------------------------- */
static int Favs_FromVdf( int app )
{
	char steamPath[MAX_PATH] = "", path[MAX_PATH * 2];
	DWORD len = sizeof( steamPath );
	HKEY key;
	if( RegOpenKeyExA( HKEY_CURRENT_USER, "Software\\Valve\\Steam", 0, KEY_READ, &key ) != ERROR_SUCCESS )
		return 0;
	if( RegQueryValueExA( key, "SteamPath", NULL, NULL, (BYTE *)steamPath, &len ) != ERROR_SUCCESS )
		steamPath[0] = 0;
	RegCloseKey( key );
	if( !steamPath[0] || !steam.user )
		return 0;
	const uint32_t account = (uint32_t)( steam.GetSteamID( steam.user ) & 0xFFFFFFFFULL );
	snprintf( path, sizeof( path ), "%s/userdata/%u/7/remote/serverbrowser_hist.vdf", steamPath, account );
	FILE *f = fopen( path, "rb" );
	if( !f )
		return 0;
	static char data[1 << 20];
	size_t n = fread( data, 1, sizeof( data ) - 1, f );
	fclose( f );
	data[n] = 0;

	/* KeyValues text: "Filters" { "Favorites" { "0" { "address" "ip:port" "appID" "10" ... } } "History" {...} } */
	char tok[256], lastKey[256] = "", addr[128] = "";
	int depth = 0, favDepth = -1, appId = -1, count = 0;
	const char *p = data;
	while( *p )
	{
		if( *p == '"' )
		{
			const char *e = strchr( p + 1, '"' );
			if( !e ) break;
			size_t l = (size_t)( e - p - 1 );
			if( l >= sizeof( tok )) l = sizeof( tok ) - 1;
			memcpy( tok, p + 1, l );
			tok[l] = 0;
			p = e + 1;
			if( lastKey[0] )
			{
				/* value of lastKey */
				if( favDepth >= 0 && depth == favDepth + 2 )
				{
					if( !_stricmp( lastKey, "address" )) snprintf( addr, sizeof( addr ), "%s", tok );
					else if( !_stricmp( lastKey, "appID" )) appId = atoi( tok );
				}
				lastKey[0] = 0;
			}
			else
				snprintf( lastKey, sizeof( lastKey ), "%s", tok );
		}
		else if( *p == '{' )
		{
			/* lastKey is the name of this block */
			if( depth == 1 && !_stricmp( lastKey, "Favorites" ))
				favDepth = depth;
			if( favDepth >= 0 && depth == favDepth + 1 )
			{
				addr[0] = 0;
				appId = -1;
			}
			lastKey[0] = 0;
			depth++;
			p++;
		}
		else if( *p == '}' )
		{
			depth--;
			if( favDepth >= 0 && depth == favDepth + 1 && addr[0] && ( appId == app || appId == 0 ))
			{
				printf( "fav %s\n", addr );
				count++;
			}
			if( depth == favDepth )
				favDepth = -1;
			lastKey[0] = 0;
			p++;
		}
		else
			p++;
	}
	Log( "favorites: %d from %s (%u bytes)", count, path, (unsigned)n );
	{
		/* the first section names, to see how the file is organized */
		char names[512] = "";
		const char *q = data;
		int d = 0, shown = 0;
		while( *q && shown < 12 )
		{
			if( *q == '{' ) d++;
			else if( *q == '}' ) d--;
			else if( *q == '"' && d <= 1 )
			{
				const char *e = strchr( q + 1, '"' );
				if( !e ) break;
				const char *after = e + 1;
				while( *after == ' ' || *after == '\t' || *after == '\r' || *after == '\n' ) after++;
				if( *after == '{' )
				{
					char nm[64];
					size_t l = (size_t)( e - q - 1 );
					if( l > 60 ) l = 60;
					memcpy( nm, q + 1, l ); nm[l] = 0;
					strncat( names, nm, sizeof( names ) - strlen( names ) - 3 );
					strncat( names, " ", sizeof( names ) - strlen( names ) - 1 );
					shown++;
				}
				q = e;
			}
			q++;
		}
		Log( "favorites: vdf sections: %s", names );
	}
	return count;
}

static void Favs_List( const char *gamedir )
{
	const int app = AppIdForGamedir( gamedir );
	int count = 0;
	if( steam.mm && steam.GetFavoriteGameCount && steam.GetFavoriteGame )
	{
		const int total = steam.GetFavoriteGameCount( steam.mm );
		struct { uint32_t app, flags; int n; } seen[16];
		int nseen = 0;
		for( int i = 0; i < total; i++ )
		{
			uint32_t appid = 0, ip = 0, flags = 0, last = 0;
			uint16_t port = 0, qport = 0;
			if( !steam.GetFavoriteGame( steam.mm, i, &appid, &ip, &port, &qport, &flags, &last ))
				continue;
			/* what Steam gives, for the log (AppID and kind of the entries) */
			{
				int k;
				for( k = 0; k < nseen; k++ )
					if( seen[k].app == appid && seen[k].flags == flags ) { seen[k].n++; break; }
				if( k == nseen && nseen < 16 ) { seen[nseen].app = appid; seen[nseen].flags = flags; seen[nseen].n = 1; nseen++; }
			}
			/* 1: favorite (2 is the history). The favorites added from the game's own server browser
			   (GoldSrc) are saved by Steam with AppID 0: they are taken too */
			if(( (int)appid != app && appid != 0 ) || !( flags & 1 ) || !ip || !port )
				continue;
			printf( "fav %u.%u.%u.%u:%u\n", ( ip >> 24 ) & 255, ( ip >> 16 ) & 255, ( ip >> 8 ) & 255, ip & 255, port );
			count++;
		}
		Log( "favorites: %d of %d from Steam (AppID %d)", count, total, app );
		for( int k = 0; k < nseen; k++ )
			Log( "favorites:   AppID %u flags %u: %d", seen[k].app, seen[k].flags, seen[k].n );
	}
	if( !count )
		count = Favs_FromVdf( app );
	printf( "favdone %d\n", count );
	fflush( stdout );
}

static void SL_Request( const char *gamedir )
{
	if( !steam.servers || !steam.RequestInternetServerList )
	{
		printf( "sldone -1\n" );
		fflush( stdout );
		Log( "server list: ISteamMatchmakingServers unavailable" );
		return;
	}
	if( sl_req )
	{
		if( steam.CancelQuery ) steam.CancelQuery( steam.servers, sl_req );
		if( steam.ReleaseRequest ) steam.ReleaseRequest( steam.servers, sl_req );
		sl_req = NULL;
	}
	static mmkv_t filters[1];
	static void *pfilters;
	memset( filters, 0, sizeof( filters ));
	strcpy( filters[0].key, "gamedir" );
	snprintf( filters[0].value, sizeof( filters[0].value ), "%s", gamedir && *gamedir ? gamedir : "cstrike" );
	pfilters = filters;
	sl_count = 0;
	sl_done = 0;
	/* AppID 10 = Counter-Strike: the list Steam shows in its server browser */
	sl_req = steam.RequestInternetServerList( steam.servers, 10, &pfilters, 1, &sl_resp );
	Log( "server list: request sent (%s)", filters[0].value );
}

/* entry point of "steam-broker.exe --mm-helper" */
static int RunMMHelper( void )
{
	HANDLE in = GetStdHandle( STD_INPUT_HANDLE );
	char line[512];
	int len = 0;

	WSADATA wsa;

	logout = stderr;
	is_mm_helper = 1;
	WSAStartup( MAKEWORD( 2, 2 ), &wsa );
	timeBeginPeriod( 1 );
	/* Lobbies live under AppID 480 (Spacewar, Valve's public Steamworks test
	   app, usable by every Steam account). AppID 70 (Half-Life) also works but
	   requires owning Half-Life. Override with STEAM_BROKER_MM_APPID. */
	char appid[16] = "480";
	GetEnvironmentVariableA( "STEAM_BROKER_MM_APPID", appid, sizeof( appid ));
	if( atoi( appid ) <= 0 )
		strcpy( appid, "480" );
	SetEnvironmentVariableA( "STEAM_BROKER_FORCE_APPID", appid );
	if( !SteamInit( atoi( appid )))
	{
		printf( "error Steam lobbies unavailable (AppID %s), see steam-broker.log\n", appid );
		fflush( stdout );
		return 1;
	}

	if( steam.SetRichPresence )
		steam.SetRichPresence( steam.friends, "cstest", "1" ); /* friends see we run the game */

	/* tell the ticket broker Steam knows us now (it registers Counter-Strike after us, see Helper_StartFirst) */
	{
		char name[64];
		snprintf( name, sizeof( name ), "Local\\csops_mm_ready_%lu", (unsigned long)GetCurrentProcessId( ));
		HANDLE ev = OpenEventA( EVENT_MODIFY_STATE, FALSE, name );
		if( ev ) { SetEvent( ev ); CloseHandle( ev ); }
	}

	/* relay callbacks must be in place before any peer can reach us */
	if( steam.SetDebugOutput )
		steam.SetDebugOutput( steam.netutils, 5 /* Msg */, Relay_DebugOutput );
	if( steam.SetGlobalSessionRequest )
		steam.SetGlobalSessionRequest( steam.netutils, Relay_SessionRequest );
	if( steam.SetGlobalSessionFailed )
		steam.SetGlobalSessionFailed( steam.netutils, Relay_SessionFailed );

	for( ;; )
	{
		DWORD avail = 0, got = 0;
		char c;

		steam.RunCallbacks( );
		MM_Frame( NULL );
		Party_Frame( );
		Relay_Pump( );

		if( !PeekNamedPipe( in, NULL, 0, NULL, &avail, NULL ))
			break; /* parent gone */

		while( avail-- > 0 && ReadFile( in, &c, 1, &got, NULL ) && got )
		{
			if( c == '\r' ) continue;
			if( c != '\n' )
			{
				if( len < (int)sizeof( line ) - 1 ) line[len++] = c;
				continue;
			}
			line[len] = 0;
			len = 0;
			if( !strncmp( line, "find ", 5 ))
				MM_Command( NULL, "sb_mm_find", line + 5 );
			else if( !strcmp( line, "cancel" ))
				MM_Command( NULL, "sb_mm_cancel", line );
			else if( !strcmp( line, "accept" ))
				MM_Command( NULL, "sb_mm_accept", line );
			else if( !strcmp( line, "decline" ))
				MM_Command( NULL, "sb_mm_decline", line );
			else if( !strncmp( line, "serve ", 6 ))
				Relay_Serve( atoi( line + 6 ));
			else if( line[0] == 'p' && ( !strncmp( line, "pinvite ", 8 ) || !strncmp( line, "paccept ", 8 ) || !strncmp( line, "pdecline ", 9 ) || !strcmp( line, "pleave" )))
				Party_Command( line );
			else if( !strcmp( line, "presence" ))
				;
			else if( !strncmp( line, "where ", 6 ))
			{
				/* CS:OPS: the server we play on, for the friends' "join" button (none = menu) */
				snprintf( party.where, sizeof( party.where ), "%s", strcmp( line + 6, "none" ) ? line + 6 : "" );
				if( steam.SetRichPresence )
					steam.SetRichPresence( steam.friends, "cstest_srv", party.where );
				fl_tick = 0;
			}
			else if( !strncmp( line, "favs", 4 ))
				Favs_List( line[4] == ' ' ? line + 5 : "cstrike" );
			else if( !strncmp( line, "slist", 5 ))
				SL_Request( line[5] == ' ' ? line + 6 : "cstrike" );
			else if( !strcmp( line, "hostcheck" ))
			{
				if( mm.state == MM_FOUND && mm.lobby )
				{
					steam.SetLobbyMemberData( steam.mm, mm.lobby, "lost", "1" );
					mm.hostcheck = 1;
					mm.hostcheck_at = GetTickCount( );
					Log( "mm: lost the server, checking the host" );
				}
				else
				{
					printf( "selflost\n" );
					fflush( stdout );
				}
			}
			else if( !strncmp( line, "rejoin ", 7 ))
			{
				unsigned long long host = 0, lobby = 0;
				sscanf( line + 7, "%llu %llu", &host, &lobby );
				if( relay.active && !relay.is_host && mm.host == host )
				{
					/* still relaying: just tell the game to connect again */
					mm.last_line[0] = 0;
					MM_Send( NULL, "relay 127.0.0.1:%d", Relay_SocketPort( relay.proxy ));
				}
				else
				{
					/* fresh helper (game restarted): talk to the host directly */
					MM_Leave( );
					mm.host = host;
					mm.lobby = 0;
					mm.rejoin = 1;
					mm.state = MM_FOUND;
					Relay_Start( 0 );
					Log( "mm: reconnecting to host %llu", host );
				}
			}
			else if( !strncmp( line, "final ", 6 ))
			{
				/* host: publish the final score for the players who left (see MM_Frame) */
				if( mm.lobby && steam.SetLobbyMemberData )
				{
					steam.SetLobbyMemberData( steam.mm, mm.lobby, "final", line + 6 );
					Log( "mm: final score published: %s", line + 6 );
				}
			}
			else if( !strcmp( line, "quit" ))
				goto done;
		}

		if( relay.active )
		{
			/* relaying game traffic: wake up as soon as a local packet arrives */
			fd_set fds;
			struct timeval tv = { 0, 1000 };
			int any = 0;
			FD_ZERO( &fds );
			if( !relay.is_host && relay.proxy != INVALID_SOCKET ) { FD_SET( relay.proxy, &fds ); any = 1; }
			for( int i = 0; i < relay.npeers; i++ ) { FD_SET( relay.peers[i].s, &fds ); any = 1; }
			if( any ) select( 0, &fds, NULL, NULL, &tv );
			else Sleep( 1 );
		}
		else Sleep( 50 );
	}
done:
	MM_Leave( );
	Party_Leave( );
	steam.Shutdown( );
	return 0;
}

/*
CS:OPS: Steam avatars for the scoreboard. "sb_avatar <steamid64>" asks for one;
the broker writes it as <game folder>\<gamedir>\avatars\<steamid64>.tga (64x64)
and the game loads it from there. Avatars already on disk for less than a day are
not fetched again.
*/
static char av_gamedir[64] = "cstrike";
static struct { uint64_t id; DWORD start; DWORD next; } av_q[64];
static int av_n;

static void Avatar_Path( uint64_t id, char *out, size_t len, int dironly )
{
	char exe[MAX_PATH], *slash;
	GetModuleFileNameA( NULL, exe, sizeof( exe ));
	if(( slash = strrchr( exe, '\\' ))) *slash = 0;
	if( dironly )
		snprintf( out, len, "%s\\%s\\avatars", exe, av_gamedir );
	else
		snprintf( out, len, "%s\\%s\\avatars\\%llu.tga", exe, av_gamedir, (unsigned long long)id );
}

static int Avatar_Fresh( uint64_t id )
{
	char path[MAX_PATH];
	WIN32_FILE_ATTRIBUTE_DATA fa;
	Avatar_Path( id, path, sizeof( path ), 0 );
	if( !GetFileAttributesExA( path, GetFileExInfoStandard, &fa ))
		return 0;
	FILETIME now;
	GetSystemTimeAsFileTime( &now );
	const uint64_t t = ((uint64_t)fa.ftLastWriteTime.dwHighDateTime << 32 ) | fa.ftLastWriteTime.dwLowDateTime;
	const uint64_t n = ((uint64_t)now.dwHighDateTime << 32 ) | now.dwLowDateTime;
	return n - t < 24ULL * 3600 * 10000000ULL;
}

/* avatars saved before the fix were often Steam's "?" placeholder: the old cache is dropped once */
static void Avatar_PurgeOldCache( void )
{
	static int done;
	char dir[MAX_PATH], path[MAX_PATH + 32];
	if( done )
		return;
	done = 1;
	Avatar_Path( 0, dir, sizeof( dir ), 1 );
	snprintf( path, sizeof( path ), "%s\\cache_v2", dir );
	if( GetFileAttributesA( path ) != INVALID_FILE_ATTRIBUTES )
		return;
	WIN32_FIND_DATAA fd;
	char pat[MAX_PATH + 8];
	snprintf( pat, sizeof( pat ), "%s\\*.tga", dir );
	HANDLE h = FindFirstFileA( pat, &fd );
	int n = 0;
	if( h != INVALID_HANDLE_VALUE )
	{
		do
		{
			char f[MAX_PATH * 2];
			snprintf( f, sizeof( f ), "%s\\%s", dir, fd.cFileName );
			if( DeleteFileA( f )) n++;
		} while( FindNextFileA( h, &fd ));
		FindClose( h );
	}
	CreateDirectoryA( dir, NULL );
	FILE *m = fopen( path, "wb" );
	if( m ) fclose( m );
	Log( "avatars: old cache dropped (%d files)", n );
}

static void Avatar_Request( const char *arg )
{
	Avatar_PurgeOldCache( );
	const uint64_t id = _strtoui64( arg, NULL, 10 );
	if(( id >> 32 ) != 0x01100001ULL || !( id & 0xFFFFFFFFULL )) /* individual accounts of the public universe */
		return;
	if( Avatar_Fresh( id ))
		return;
	for( int i = 0; i < av_n; i++ )
		if( av_q[i].id == id )
			return;
	if( av_n >= (int)( sizeof( av_q ) / sizeof( av_q[0] )))
		return;
	av_q[av_n].id = id;
	av_q[av_n].start = GetTickCount( );
	av_q[av_n].next = 0;
	av_n++;
}

static int Avatar_Save( uint64_t id, int img )
{
	uint32_t w = 0, h = 0;
	if( !steam.GetImageSize( steam.utils, img, &w, &h ) || !w || !h || w > 256 || h > 256 )
		return 0;
	uint8_t *rgba = (uint8_t *)malloc( w * h * 4 );
	if( !rgba )
		return 0;
	if( !steam.GetImageRGBA( steam.utils, img, rgba, (int)( w * h * 4 )))
	{
		free( rgba );
		return 0;
	}
	char dir[MAX_PATH], path[MAX_PATH], tmp[MAX_PATH + 8];
	Avatar_Path( id, dir, sizeof( dir ), 1 );
	CreateDirectoryA( dir, NULL );
	Avatar_Path( id, path, sizeof( path ), 0 );
	snprintf( tmp, sizeof( tmp ), "%s.part", path );
	FILE *f = fopen( tmp, "wb" );
	if( !f )
	{
		free( rgba );
		return 0;
	}
	/* uncompressed 32-bit TGA, rows from the top */
	uint8_t hdr[18] = { 0 };
	hdr[2] = 2;
	hdr[12] = w & 0xFF; hdr[13] = w >> 8;
	hdr[14] = h & 0xFF; hdr[15] = h >> 8;
	hdr[16] = 32;
	hdr[17] = 0x28; /* 8 alpha bits, top-left origin */
	fwrite( hdr, 1, sizeof( hdr ), f );
	for( uint32_t i = 0; i < w * h; i++ )
	{
		const uint8_t px[4] = { rgba[i * 4 + 2], rgba[i * 4 + 1], rgba[i * 4], rgba[i * 4 + 3] };
		fwrite( px, 1, 4, f );
	}
	fclose( f );
	free( rgba );
	if( !MoveFileExA( tmp, path, MOVEFILE_REPLACE_EXISTING ))
	{
		DeleteFileA( tmp );
		return 0;
	}
	return 1;
}

static void Avatar_Tick( void )
{
	if( !av_n )
		return;
	if( !steam.friends || !steam.utils || !steam.RequestUserInformation || !steam.GetMediumFriendAvatar
		|| !steam.GetImageSize || !steam.GetImageRGBA )
	{
		av_n = 0;
		return;
	}
	const DWORD now = GetTickCount( );
	for( int i = 0; i < av_n; )
	{
		int done = 0;
		if( now < av_q[i].next )
		{
			i++;
			continue;
		}
		av_q[i].next = now + 200;
		/* loads the avatar of a player who is not a friend (false: name only is not enough).
		   true = Steam is still fetching it: until then GetMediumFriendAvatar gives the "?"
		   placeholder, which must not be saved */
		const int pending = steam.RequestUserInformation( steam.friends, av_q[i].id, 0 );
		const int img = pending ? -1 : steam.GetMediumFriendAvatar( steam.friends, av_q[i].id );
		if( img > 0 )
		{
			if( !Avatar_Save( av_q[i].id, img ))
				Log( "avatar %llu: could not be saved", (unsigned long long)av_q[i].id );
			done = 1;
		}
		else if( now - av_q[i].start > 15000 ) /* no avatar (or Steam does not answer) */
			done = 1;
		if( done )
			av_q[i] = av_q[--av_n];
		else
			i++;
	}
}

static void CleanupTicket( session_t *s )
{
	if( s->state == ST_TICKET && steam.user )
	{
		Log( "terminating game connection" );
		steam.Terminate( steam.user, s->ip, s->port );
		s->state = ST_ACTIVE;
	}
}

static result_t HandleCommand( session_t *s, char *text )
{
	char *rest = text;
	while( *rest && *rest != ' ' && *rest != '\t' && *rest != '\n' ) rest++;
	if( *rest ) *rest++ = 0;

	if( strcmp( text, "sb_avatar" ))
		Log( "got %s", text );

	if( !strcmp( text, "sb_gamedir" ))
	{
		char gamedir[256];
		if( s->state != ST_IDLE ) { Log( "error: session already active" ); return RES_ERROR; }
		if( sscanf( rest, "%255s", gamedir ) != 1 ) { Log( "error: missing gamedir" ); return RES_ERROR; }
		int app = AppIdForGamedir( gamedir );
		if( !strpbrk( gamedir, "\\/:." ))
			snprintf( av_gamedir, sizeof( av_gamedir ), "%s", gamedir );
		Log( "activating session for gamedir \"%s\" (AppID %d)", gamedir, app );
		if( steam.app_id && steam.app_id != app ) { Log( "error: already initialized with another AppID" ); return RES_ERROR; }
		if( !steam.app_id )
			Helper_StartFirst( ); /* friends see the game, not Spacewar */
		if( !steam.app_id && !SteamInit( app ))
			return RES_ERROR;
		s->state = ST_ACTIVE;
		return RES_CONTINUE;
	}

	if( !strcmp( text, "sb_connect" ))
	{
		char adr[64];
		unsigned long long server_id;
		int secure, challenge;
		uint32_t ip; uint16_t port;
		static uint8_t ticket[2048];
		static uint8_t payload[sizeof( RESPONSE_HEADER ) + 16 + sizeof( ticket )];

		if( s->state == ST_IDLE ) { Log( "error: session not active" ); return RES_ERROR; }
		CleanupTicket( s ); /* a new connect replaces a previous one */
		if( sscanf( rest, "%63s %llu %d %d", adr, &server_id, &secure, &challenge ) != 4 || !ParseAddr( adr, &ip, &port ))
		{
			Log( "error: bad sb_connect arguments: %s", rest );
			return RES_ERROR;
		}
		Log( "initiate_game_connection: %s %llu %d %d", adr, server_id, secure, challenge );
		int len = steam.Initiate( steam.user, ticket, sizeof( ticket ), (uint64_t)server_id, ip, port, secure != 0 );
		if( len <= 0 )
		{
			Log( "error: steam refused to issue auth ticket" );
			return RES_ERROR;
		}
		s->state = ST_TICKET;
		s->challenge = challenge;
		s->ip = ip;
		s->port = port;

		uint64_t sid = steam.GetSteamID( steam.user );
		uint32_t tlen = (uint32_t)len;
		size_t off = 0;
		memcpy( payload + off, RESPONSE_HEADER, sizeof( RESPONSE_HEADER ) - 1 ); off += sizeof( RESPONSE_HEADER ) - 1;
		memcpy( payload + off, &challenge, 4 ); off += 4; /* little-endian on x86 */
		memcpy( payload + off, &sid, 8 ); off += 8;
		memcpy( payload + off, &tlen, 4 ); off += 4;
		memcpy( payload + off, ticket, tlen ); off += tlen;
		Log( "steam ticket size: %d, sending response", len );
		return SendFrame( s->sock, payload, (uint16_t)off ) ? RES_CONTINUE : RES_ERROR;
	}

	if( !strcmp( text, "sb_disconnect" ))
	{
		char adr[64];
		int challenge;
		if( s->state != ST_TICKET ) { Log( "warning: disconnect without ticket" ); return RES_CONTINUE; }
		if( sscanf( rest, "%63s %d", adr, &challenge ) == 2 && challenge != s->challenge )
			Log( "warning: challenge mismatch on disconnect" );
		CleanupTicket( s );
		return RES_CONTINUE;
	}

	if( !strcmp( text, "sb_terminate" ))
	{
		CleanupTicket( s );
		Helper_Stop( );
		return RES_TERMINATE;
	}

	if( !strcmp( text, "sb_mm_left" ) || !strcmp( text, "sb_mm_back" ) || !strcmp( text, "sb_mm_done" )
		|| !strcmp( text, "sb_mm_reconnect" ) || !strcmp( text, "sb_mm_hostcheck" ))
	{
		active_match_t am;
		const int have = AM_Read( &am );
		char msg[128];

		if( !strcmp( text, "sb_mm_hostcheck" ))
		{
			s->am_live = 0;
			if( helper.proc )
				Helper_Write( "hostcheck" );
			else
			{
				snprintf( msg, sizeof( msg ), "sb_mm\nselflost" );
				SendFrame( s->sock, msg, (uint16_t)strlen( msg ));
			}
		}
		else if( !strcmp( text, "sb_mm_left" ))
		{
			s->am_live = 0;
			if( have )
			{
				am.deadline = (long long)time( NULL ) + AM_RECONNECT_SECONDS;
				AM_Write( &am );
				Log( "ranked: left the match, %d s to reconnect", AM_RECONNECT_SECONDS );
			}
			s->last_am_tick = 0;
		}
		else if( !strcmp( text, "sb_mm_back" ))
		{
			s->am_live = 1;
			if( have && am.deadline )
			{
				am.deadline = 0;
				am.heartbeat = (long long)time( NULL );
				AM_Write( &am );
				Log( "ranked: back in the match" );
			}
		}
		else if( !strcmp( text, "sb_mm_done" ))
		{
			s->am_live = 0;
			if( have && !strncmp( rest, "clean", 5 ))
				Rep_Add( am.host, -REP_CLEAN_MS ); /* full match hosted: trust regained */
			AM_Delete( );
			Log( "ranked: match over (%s)", rest );
		}
		else /* sb_mm_reconnect */
		{
			if( have && am.deadline && (long long)time( NULL ) < am.deadline && Helper_Start( ))
			{
				snprintf( msg, sizeof( msg ), "rejoin %llu %llu", am.host, am.lobby );
				Helper_Write( msg );
				Log( "ranked: reconnecting to host %llu", am.host );
			}
			else
			{
				snprintf( msg, sizeof( msg ), "sb_mm\nerror the match can't be joined anymore" );
				SendFrame( s->sock, msg, (uint16_t)strlen( msg ));
			}
		}
		return RES_CONTINUE;
	}

	if( !strcmp( text, "sb_mm_final" ))
	{
		char line[64];
		int a = 0, b = 0;
		if( sscanf( rest, "%d %d", &a, &b ) == 2 && helper.proc )
		{
			snprintf( line, sizeof( line ), "final %d %d", a, b );
			Helper_Write( line );
		}
		return RES_CONTINUE;
	}

	if( !strcmp( text, "sb_mm_find" ))
	{
		char line[256];
		active_match_t am;
		if( AM_Read( &am ))
		{
			const char *msg = "sb_mm\nerror finish your ranked match first (reconnect or wait for the abandon)";
			SendFrame( s->sock, msg, (uint16_t)strlen( msg ));
			return RES_CONTINUE;
		}
		if( !Helper_Start( ))
		{
			const char *msg = "sb_mm\nerror could not start matchmaking helper";
			SendFrame( s->sock, msg, (uint16_t)strlen( msg ));
			return RES_CONTINUE;
		}
		snprintf( line, sizeof( line ), "find %s", rest );
		Helper_Write( line );
		return RES_CONTINUE;
	}

	if( !strcmp( text, "sb_mm_accept" ) || !strcmp( text, "sb_mm_decline" ))
	{
		Helper_Write( !strcmp( text, "sb_mm_accept" ) ? "accept" : "decline" );
		return RES_CONTINUE;
	}

	if( !strcmp( text, "sb_mm_serve" ))
	{
		char line[64];
		snprintf( line, sizeof( line ), "serve %d", atoi( rest ));
		Helper_Write( line );
		return RES_CONTINUE;
	}

	if( !strcmp( text, "sb_mm_favs" ))
	{
		char line[96];
		if( Helper_Start( ))
		{
			snprintf( line, sizeof( line ), "favs %s", rest && *rest ? rest : "cstrike" );
			Helper_Write( line );
		}
		else
		{
			const char *msg = "sb_mm\nfavdone -1";
			SendFrame( s->sock, msg, (uint16_t)strlen( msg ));
		}
		return RES_CONTINUE;
	}

	if( !strcmp( text, "sb_avatar" ))
	{
		if( s->state != ST_IDLE && steam.app_id )
			Avatar_Request( rest );
		return RES_CONTINUE;
	}

	if( !strcmp( text, "sb_mm_slist" ))
	{
		char line[96];
		if( Helper_Start( ))
		{
			snprintf( line, sizeof( line ), "slist %s", rest && *rest ? rest : "cstrike" );
			Helper_Write( line );
		}
		else
		{
			const char *msg = "sb_mm\nsldone -1";
			SendFrame( s->sock, msg, (uint16_t)strlen( msg ));
		}
		return RES_CONTINUE;
	}

	if( !strcmp( text, "sb_mm_where" ))
	{
		char line[80];
		if( Helper_Start( ))
		{
			snprintf( line, sizeof( line ), "where %.60s", rest && *rest ? rest : "none" );
			Helper_Write( line );
		}
		return RES_CONTINUE;
	}

	if( !strcmp( text, "sb_mm_presence" ))
	{
		if( Helper_Start( ))
			Helper_Write( "presence" );
		return RES_CONTINUE;
	}

	if( !strcmp( text, "sb_mm_party" ))
	{
		char line[128];
		if( Helper_Start( ))
		{
			snprintf( line, sizeof( line ), "p%s", rest ); /* invite <id> | accept <lobby> | decline <lobby> | leave */
			Helper_Write( line );
		}
		return RES_CONTINUE;
	}

	if( !strcmp( text, "sb_mm_cancel" ))
	{
		/* the helper stays (party, presence): it leaves the match lobby */
		if( helper.proc )
			Helper_Write( "cancel" );
		const char *msg = "sb_mm\nidle";
		SendFrame( s->sock, msg, (uint16_t)strlen( msg ));
		return RES_CONTINUE;
	}

	Log( "error: unknown command" );
	return RES_ERROR;
}

/* reconnection window and leftover abandons (every second) */
static void AM_Tick( session_t *s )
{
	active_match_t am;
	char msg[128];
	const long long now = (long long)time( NULL );

	if( GetTickCount( ) - s->last_am_tick < 1000 && s->last_am_tick )
		return;
	s->last_am_tick = GetTickCount( );

	const int startup = !s->startup_checked;

	if( !AM_Read( &am ))
	{
		/* game started with the snapshot of an unfinished match and no match
		   to come back to (host, or record removed): the abandon stands */
		if( startup && Ranked_SnapshotExists( ))
		{
			Log( "ranked: unfinished match without reconnection, abandon" );
			snprintf( msg, sizeof( msg ), "sb_mm\nabandon" );
			SendFrame( s->sock, msg, (uint16_t)strlen( msg ));
		}
		s->startup_checked = 1;
		return;
	}
	s->startup_checked = 1;

	if( !am.deadline )
	{
		if( s->am_live )
		{
			if( now - am.heartbeat >= 30 )
			{
				am.heartbeat = now;
				AM_Write( &am );
			}
			return;
		}
		if( !startup )
			return; /* match just found, the game is connecting */
		/* the game was closed or crashed during the match */
		am.deadline = am.heartbeat + AM_RECONNECT_SECONDS + 30;
		AM_Write( &am );
		Log( "ranked: the game left the match, reconnection open until %lld", am.deadline );
	}

	if( now >= am.deadline )
	{
		Log( "ranked: reconnection window over, abandon confirmed" );
		AM_Delete( );
		snprintf( msg, sizeof( msg ), "sb_mm\nabandon" );
	}
	else
		snprintf( msg, sizeof( msg ), "sb_mm\nreconnect %d %s", (int)( am.deadline - now ), am.map );
	SendFrame( s->sock, msg, (uint16_t)strlen( msg ));
}

static result_t RunSession( session_t *s )
{
	static uint8_t rx[MAX_PAYLOAD * 2 + 64];
	size_t pos = 0;
	DWORD timeout = 100;

	setsockopt( s->sock, SOL_SOCKET, SO_RCVTIMEO, (const char *)&timeout, sizeof( timeout ));

	for( ;; )
	{
		if( steam.app_id )
		{
			steam.RunCallbacks( );
			Avatar_Tick( );
		}
		Helper_Poll( s );
		if( s->state != ST_IDLE )
			AM_Tick( s );

		int n = recv( s->sock, (char *)rx + pos, (int)( sizeof( rx ) - 1 - pos ), 0 );
		if( n == 0 )
		{
			Log( "connection closed by peer" );
			CleanupTicket( s );
			Helper_Stop( );
			return steam.app_id ? RES_TERMINATE : RES_CONTINUE;
		}
		if( n == SOCKET_ERROR )
		{
			int e = WSAGetLastError( );
			if( e == WSAETIMEDOUT || e == WSAEWOULDBLOCK )
				continue;
			Log( "recv error %d", e );
			CleanupTicket( s );
			return steam.app_id ? RES_TERMINATE : RES_CONTINUE;
		}
		pos += n;

		while( pos >= 6 )
		{
			if( memcmp( rx, FRAME_HEADER, 4 ))
			{
				Log( "error: invalid frame magic" );
				return RES_ERROR;
			}
			size_t plen = rx[4] | ( rx[5] << 8 );
			if( plen > MAX_PAYLOAD )
			{
				Log( "error: frame too large" );
				return RES_ERROR;
			}
			if( pos < 6 + plen )
				break;

			char cmd[MAX_PAYLOAD + 1];
			memcpy( cmd, rx + 6, plen );
			cmd[plen] = 0;
			memmove( rx, rx + 6 + plen, pos - 6 - plen );
			pos -= 6 + plen;

			result_t r = HandleCommand( s, cmd );
			if( r != RES_CONTINUE )
				return r;
		}
	}
}

static int RunBroker( const char *addr )
{
	WSADATA wsa;
	char host[64] = "127.0.0.1";
	unsigned port = 27420;
	const char *colon = strrchr( addr, ':' );

	if( colon && colon - addr < (int)sizeof( host ))
	{
		memcpy( host, addr, colon - addr );
		host[colon - addr] = 0;
		port = (unsigned)atoi( colon + 1 );
	}

	Log( "Welcome to Steam Broker! (Windows)" );
	WSAStartup( MAKEWORD( 2, 2 ), &wsa );

	SOCKET ls = socket( AF_INET, SOCK_STREAM, IPPROTO_TCP );
	struct sockaddr_in sa = { 0 };
	sa.sin_family = AF_INET;
	sa.sin_port = htons( (u_short)port );
	inet_pton( AF_INET, host, &sa.sin_addr );

	BOOL excl = TRUE;
	setsockopt( ls, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *)&excl, sizeof( excl ));

	if( ls == INVALID_SOCKET || bind( ls, (struct sockaddr *)&sa, sizeof( sa )) == SOCKET_ERROR || listen( ls, 1 ) == SOCKET_ERROR )
	{
		Log( "error: failed to listen on %s:%u (error %d) - another broker running?", host, port, WSAGetLastError( ));
		return EXIT_BIND_FAILED;
	}
	Log( "Started TCP server at %s:%u", host, port );

	for( ;; )
	{
		fd_set fds;
		struct timeval tv = { 0, 100000 };
		FD_ZERO( &fds );
		FD_SET( ls, &fds );

		if( steam.app_id )
			steam.RunCallbacks( );

		if( select( 0, &fds, NULL, NULL, &tv ) <= 0 )
			continue;

		struct sockaddr_in peer;
		int plen = sizeof( peer );
		SOCKET cs = accept( ls, (struct sockaddr *)&peer, &plen );
		if( cs == INVALID_SOCKET )
			continue;

		char pip[64];
		inet_ntop( AF_INET, &peer.sin_addr, pip, sizeof( pip ));
		Log( "Accepted connection from %s:%u", pip, ntohs( peer.sin_port ));

		BOOL nodelay = TRUE;
		setsockopt( cs, IPPROTO_TCP, TCP_NODELAY, (const char *)&nodelay, sizeof( nodelay ));

		session_t s;
		memset( &s, 0, sizeof( s ));
		s.sock = cs;
		s.state = ST_IDLE;
		result_t r = RunSession( &s );
		Helper_Stop( );
		closesocket( cs );

		if( r == RES_TERMINATE || ( r == RES_ERROR && steam.app_id ))
		{
			Log( "session over, exiting for restart" );
			if( steam.app_id )
				steam.Shutdown( );
			closesocket( ls );
			return EXIT_RESTART;
		}
		Log( "session ended, awaiting next connection" );
	}
}

static int GameRunning( void )
{
	PROCESSENTRY32 pe = { sizeof( pe ) };
	HANDLE snap = CreateToolhelp32Snapshot( TH32CS_SNAPPROCESS, 0 );
	int found = 0;

	if( snap == INVALID_HANDLE_VALUE )
		return 1;
	if( Process32First( snap, &pe ))
	{
		do
		{
			if( !_stricmp( pe.szExeFile, "xash3d.exe" ))
			{
				found = 1;
				break;
			}
		} while( Process32Next( snap, &pe ));
	}
	CloseHandle( snap );
	return found;
}

/* Parent process: relaunch the broker after every game session,
   and stop once the game itself has exited. */
static int Supervise( const char *addr )
{
	char exe[MAX_PATH], log[MAX_PATH], cmdline[MAX_PATH * 2];
	int quick_failures = 0;
	HANDLE mutex;

	mutex = CreateMutexA( NULL, TRUE, "Local\\XashSteamBrokerSupervisor" );
	if( mutex && GetLastError( ) == ERROR_ALREADY_EXISTS )
		return 0; /* already running */

	GetModuleFileNameA( NULL, exe, sizeof( exe ));
	strcpy( log, exe );
	char *dot = strrchr( log, '.' );
	strcpy( dot ? dot : log + strlen( log ), ".log" );
	snprintf( cmdline, sizeof( cmdline ), "\"%s\" %s", exe, addr );
	SetEnvironmentVariableA( CHILD_ENV, "1" );

	for( ;; )
	{
		SECURITY_ATTRIBUTES sa = { sizeof( sa ), NULL, TRUE };
		HANDLE hlog = CreateFileA( log, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
		STARTUPINFOA si = { sizeof( si ) };
		PROCESS_INFORMATION pi;
		DWORD code = 1;

		si.dwFlags = STARTF_USESTDHANDLES;
		si.hStdOutput = si.hStdError = hlog;
		si.hStdInput = NULL;

		DWORD start = GetTickCount( );
		if( !CreateProcessA( exe, cmdline, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi ))
		{
			if( hlog != INVALID_HANDLE_VALUE ) CloseHandle( hlog );
			return 1;
		}
		WaitForSingleObject( pi.hProcess, INFINITE );
		GetExitCodeProcess( pi.hProcess, &code );
		CloseHandle( pi.hProcess );
		CloseHandle( pi.hThread );
		if( hlog != INVALID_HANDLE_VALUE ) CloseHandle( hlog );

		if( code == EXIT_BIND_FAILED )
			return 0;

		/* the game closed its broker session: if the game is gone too, stop */
		int alive = 0;
		for( int i = 0; i < 20 && ( alive = GameRunning( )); i++ )
			Sleep( 500 );
		if( !alive )
			return 0;
		if( GetTickCount( ) - start < 5000 )
		{
			if( ++quick_failures >= 10 )
				return 1;
			Sleep( 2000 );
		}
		else quick_failures = 0;
	}
}

int main( int argc, char **argv )
{
	const char *addr = argc > 1 ? argv[1] : DEFAULT_LISTEN;
	char buf[8];

	if( argc > 1 && !strcmp( argv[1], "--mm-helper" ))
		return RunMMHelper( );

	if( !GetEnvironmentVariableA( CHILD_ENV, buf, sizeof( buf )))
		return Supervise( addr );

	return RunBroker( addr );
}
