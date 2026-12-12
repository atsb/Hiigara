#ifndef ___NETWORKINTERFACE_H
#define ___NETWORKINTERFACE_H

#include <SDL3/SDL.h>
#include <SDL3/SDL_thread.h>
#ifdef HW_ENABLE_NETWORK
#include <SDL3_net/SDL_net.h>

typedef struct HWNetSocket HWNetSocket;

typedef struct IpElemTmp { Uint32 IP; struct IpElemTmp *nextIP; } IpElem;
typedef IpElem* IpList;
typedef struct { HWNetSocket *sock; Uint32 IP; Uint8 *rxBuffer; size_t rxCapacity; size_t rxLength; } Client;

void initNetwork(void);
void shutdownNetwork(void);

int broadcastStartThread(void*);
int TCPServerStartThread(void*);
void sendBroadcastPacket(const void*, int);
Uint32 connectToServer(Uint32);

Client *addSockToList(HWNetSocket*);
HWNetSocket *findSockInList(Uint32);
void removeSockFromList(int);

int checkList(Uint32, IpList);
IpList addList(Uint32, IpList);

Uint32 getMyAddress(void);
int pingSendThread(void*);

void putPacket(Uint32, unsigned char, const void*, unsigned short);
int getPacket(HWNetSocket*, unsigned char*, Uint8**, unsigned short*);

void HandleTCPMessage(Uint32, unsigned char, const void*, unsigned short);

void HandleJoinGame(Uint32, const void*, unsigned short);
void HandleJoinConfirm(Uint32, const void*, unsigned short);
void HandleGameData(const void*, unsigned short);
void HandleGameStart(const void*, unsigned short);
void HandleGameMsg(const void*, unsigned short);

#define TCPPORT 10500
#define UDPPORT 10600

#endif
#endif
