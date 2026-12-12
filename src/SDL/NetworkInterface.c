#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_thread.h>
#ifdef HW_ENABLE_NETWORK
#include <SDL3_net/SDL_net.h>
#endif
#include "NetworkInterface.h"

#ifdef HW_ENABLE_NETWORK

struct HWNetSocket
{
	NET_StreamSocket *stream;
};

SDL_Thread *listenBroadcast, *listenTCP;
static NET_DatagramSocket *broadcastSendSock;
static NET_DatagramSocket *broadcastRecvSock;
static NET_Address *broadcastAddress;
static NET_Server *tcpServer;
static HWNetSocket *clientSock;
static Client *TCPClientsConnected;
static int endNetwork, clientActive, numTCPClientConnected;

static Uint32 parseIPv4Address(const char *address)
{
	unsigned int a, b, c, d;
	unsigned int be;

	if (!address || sscanf(address, "%u.%u.%u.%u", &a, &b, &c, &d) != 4 ||
		a > 255 || b > 255 || c > 255 || d > 255)
		return 0;

	be = (a << 24) | (b << 16) | (c << 8) | d;
	return SDL_Swap32BE((Uint32)be);
}

static NET_Address *resolveAddress(const char *host)
{
	NET_Address *address = NET_ResolveHostname(host);
	if (!address)
		return NULL;
	if (NET_WaitUntilResolved(address, -1) != NET_SUCCESS)
	{
		NET_UnrefAddress(address);
		return NULL;
	}
	return address;
}

static Uint32 addressToIPv4(NET_Address *address)
{
	return parseIPv4Address(NET_GetAddressString(address));
}

static HWNetSocket *wrapStreamSocket(NET_StreamSocket *stream)
{
	HWNetSocket *sock;
	if (!stream)
		return NULL;
	sock = (HWNetSocket *)calloc(1, sizeof(*sock));
	if (!sock)
	{
		NET_DestroyStreamSocket(stream);
		return NULL;
	}
	sock->stream = stream;
	return sock;
}

static void destroyStreamSocket(HWNetSocket *sock)
{
	if (!sock)
		return;
	if (sock->stream)
		NET_DestroyStreamSocket(sock->stream);
	free(sock);
}

void initNetwork(void)
{
	SDL_PropertiesID props;

	endNetwork = 1;
	clientActive = 0;
	numTCPClientConnected = 0;
	TCPClientsConnected = NULL;
	clientSock = NULL;

	if (!NET_Init())
		exit(1);

	/* SDL3_net sockets are non-blocking. Keep one send socket and one receive socket. */
	props = SDL_CreateProperties();
	SDL_SetBooleanProperty(props, NET_PROP_DATAGRAM_SOCKET_ALLOW_BROADCAST_BOOLEAN, true);
	broadcastSendSock = NET_CreateDatagramSocket(NULL, 0, props);
	SDL_DestroyProperties(props);
	broadcastRecvSock = NET_CreateDatagramSocket(NULL, UDPPORT, 0);
	broadcastAddress = resolveAddress("255.255.255.255");

	if (!broadcastSendSock || !broadcastRecvSock || !broadcastAddress)
		exit(3);

	listenBroadcast = SDL_CreateThread(broadcastStartThread, "broadcast", NULL);
	if (!listenBroadcast)
		exit(4);

	tcpServer = NET_CreateServer(NULL, TCPPORT);
	if (!tcpServer)
		exit(5);

	listenTCP = SDL_CreateThread(TCPServerStartThread, "tcpserver", NULL);
	if (!listenTCP)
		exit(4);
}

void sendBroadcastPacket(const void *packet, int len)
{
	if (!broadcastSendSock || !broadcastAddress || len <= 0)
		return;

	if (!NET_SendDatagram(broadcastSendSock, broadcastAddress, UDPPORT, packet, len))
	{
		fprintf(stderr, "NET_SendDatagram failed: %s\n", SDL_GetError());
	}
}

void shutdownNetwork(void)
{
	int i;

	endNetwork = 0;

	if (listenBroadcast)
	{
		SDL_WaitThread(listenBroadcast, NULL);
		listenBroadcast = NULL;
	}
	if (listenTCP)
	{
		SDL_WaitThread(listenTCP, NULL);
		listenTCP = NULL;
	}

	for (i = numTCPClientConnected - 1; i >= 0; --i)
		removeSockFromList(i);

	if (clientSock)
	{
		destroyStreamSocket(clientSock);
		clientSock = NULL;
	}

	if (tcpServer)
	{
		NET_DestroyServer(tcpServer);
		tcpServer = NULL;
	}
	if (broadcastSendSock)
	{
		NET_DestroyDatagramSocket(broadcastSendSock);
		broadcastSendSock = NULL;
	}
	if (broadcastRecvSock)
	{
		NET_DestroyDatagramSocket(broadcastRecvSock);
		broadcastRecvSock = NULL;
	}
	if (broadcastAddress)
	{
		NET_UnrefAddress(broadcastAddress);
		broadcastAddress = NULL;
	}
	NET_Quit();
}

int broadcastStartThread(void *data)
{
	NET_Datagram *packet = NULL;
	IpList listIps = NULL;
	(void)data;

	while (endNetwork)
	{
		packet = NULL;
		if (NET_ReceiveDatagram(broadcastRecvSock, &packet) && packet)
		{
			Uint32 ipaddr = addressToIPv4(packet->addr);
			if (checkList(ipaddr, listIps) == -1 && ipaddr != 0)
				listIps = addList(ipaddr, listIps);

			titanReceivedLanBroadcastCB(packet->buf, packet->buflen);
			NET_DestroyDatagram(packet);
		}
		else
		{
			SDL_Delay(10);
		}
	}

	while (listIps)
	{
		IpList next = listIps->nextIP;
		free(listIps);
		listIps = next;
	}
	return 0;
}

int checkList(Uint32 ip, IpList list)
{
	while (list)
	{
		if (list->IP == ip)
			return 0;
		list = list->nextIP;
	}
	return -1;
}

IpList addList(Uint32 ip, IpList list)
{
	IpElem *node = (IpElem *)malloc(sizeof(*node));
	if (!node)
		return list;
	node->IP = ip;
	node->nextIP = list;
	return node;
}

Uint32 getMyAddress(void)
{
	NET_DatagramSocket *recvSock;
	NET_Datagram *packet = NULL;
	SDL_Thread *pingRecv;
	Uint32 ipAdd = 0;

	recvSock = NET_CreateDatagramSocket(NULL, 45268, 0);
	if (!recvSock)
		return 0;

	pingRecv = SDL_CreateThread(pingSendThread, "ping", NULL);
	if (!pingRecv)
	{
		NET_DestroyDatagramSocket(recvSock);
		return 0;
	}

	while (endNetwork)
	{
		packet = NULL;
		if (NET_ReceiveDatagram(recvSock, &packet) && packet)
		{
			ipAdd = addressToIPv4(packet->addr);
			NET_DestroyDatagram(packet);
			break;
		}
		SDL_Delay(10);
	}

	SDL_WaitThread(pingRecv, NULL);
	NET_DestroyDatagramSocket(recvSock);
	return ipAdd;
}

int pingSendThread(void *data)
{
	NET_DatagramSocket *sendSock;
	NET_Address *pingAddress;
	SDL_PropertiesID props;
	static const char message[] = "ping";
	(void)data;

	props = SDL_CreateProperties();
	SDL_SetBooleanProperty(props, NET_PROP_DATAGRAM_SOCKET_ALLOW_BROADCAST_BOOLEAN, true);
	sendSock = NET_CreateDatagramSocket(NULL, 0, props);
	SDL_DestroyProperties(props);
	if (!sendSock)
		return 1;

	pingAddress = resolveAddress("255.255.255.255");
	if (pingAddress)
	{
		SDL_Delay(100);
		NET_SendDatagram(sendSock, pingAddress, 45268, message, (int)sizeof(message));
		NET_UnrefAddress(pingAddress);
	}

	NET_DestroyDatagramSocket(sendSock);
	return 0;
}

Uint32 connectToServer(Uint32 serverIP)
{
	char host[32];
	unsigned int a, b, c, d;
	NET_Address *serverAddress;
	NET_StreamSocket *stream;
	NET_Status status;
	HWNetSocket *sock;
	Uint32 ipViewed = 0;
	int result;

	/* serverIP is the old SDL_net network-order token; convert its bytes to dotted IPv4. */
	{
		Uint32 be = SDL_Swap32BE(serverIP);
		a = (unsigned int)((be >> 24) & 0xff);
		b = (unsigned int)((be >> 16) & 0xff);
		c = (unsigned int)((be >> 8) & 0xff);
		d = (unsigned int)(be & 0xff);
	}
	snprintf(host, sizeof(host), "%u.%u.%u.%u", a, b, c, d);

	serverAddress = resolveAddress(host);
	if (!serverAddress)
		return 0;

	stream = NET_CreateClient(serverAddress, TCPPORT);
	NET_UnrefAddress(serverAddress);
	if (!stream)
		return 0;

	status = NET_WaitUntilConnected(stream, -1);
	if (status != NET_SUCCESS)
	{
		NET_DestroyStreamSocket(stream);
		return 0;
	}

	sock = wrapStreamSocket(stream);
	if (!sock)
		return 0;
	clientSock = sock;

	/* The server immediately sends the client's Homeworld IPv4 token back to it. */
	{
		Uint8 handshake[sizeof(ipViewed)];
		int received = 0;

		while (received < (int)sizeof(handshake))
		{
			result = NET_ReadFromStreamSocket(clientSock->stream, handshake + received,
				(int)sizeof(handshake) - received);
			if (result < 0 || NET_GetConnectionStatus(clientSock->stream) == NET_FAILURE)
			{
				destroyStreamSocket(clientSock);
				clientSock = NULL;
				return 0;
			}
			if (result > 0)
				received += result;
			else
				SDL_Delay(1);
		}

		memcpy(&ipViewed, handshake, sizeof(ipViewed));
	}

	clientActive = 1;
	return ipViewed;
}

int TCPServerStartThread(void *data)
{
	(void)data;

	while (endNetwork)
	{
		NET_StreamSocket *stream = NULL;
		Client *client;
		int i = 0;

		/* Drain all pending TCP accepts. */
		if (!clientActive && tcpServer)
		{
			while (NET_AcceptClient(tcpServer, &stream) && stream)
			{
				client = addSockToList(wrapStreamSocket(stream));
				if (!client)
					continue;
				if (!writeAll(client->sock, &client->IP, (int)sizeof(client->IP)))
					printf("NET_WriteToStreamSocket failed: %s\n", SDL_GetError());
			}
		}

		for (i = 0; i < numTCPClientConnected; )
		{
			int packetResult = getAndHandlePacket(TCPClientsConnected[i].sock, TCPClientsConnected[i].IP);
			if (packetResult < 0)
			{
				removeSockFromList(i);
				continue;
			}
			++i;
		}

		if (clientActive && clientSock)
		{
			int packetResult = getAndHandlePacket(clientSock, 0);
			if (packetResult < 0)
			{
				destroyStreamSocket(clientSock);
				clientSock = NULL;
				clientActive = 0;
			}
		}

		SDL_Delay(1);
	}

	return 0;
}

Client *addSockToList(HWNetSocket *sock)
{
	NET_Address *remoteIp;
	Client *client;
	Uint8 *rxBuffer;

	if (!sock || !sock->stream)
		return NULL;

	rxBuffer = (Uint8 *)malloc(65538);
	if (!rxBuffer)
	{
		destroyStreamSocket(sock);
		return NULL;
	}

	remoteIp = NET_GetStreamSocketAddress(sock->stream);
	client = (Client *)realloc(TCPClientsConnected, (size_t)(numTCPClientConnected + 1) * sizeof(*client));
	if (!client)
	{
		free(rxBuffer);
		destroyStreamSocket(sock);
		return NULL;
	}

	TCPClientsConnected = client;
	client = &TCPClientsConnected[numTCPClientConnected];
	client->sock = sock;
	client->IP = remoteIp ? addressToIPv4(remoteIp) : 0;
	client->rxCapacity = 65538;
	client->rxLength = 0;
	client->rxBuffer = rxBuffer;

	++numTCPClientConnected;
	return client;
}

void removeSockFromList(int num)
{
	Client *client;

	if (num < 0 || num >= numTCPClientConnected)
		return;

	client = &TCPClientsConnected[num];
	destroyStreamSocket(client->sock);
	free(client->rxBuffer);
	--numTCPClientConnected;

	if (num < numTCPClientConnected)
		memmove(&TCPClientsConnected[num], &TCPClientsConnected[num + 1],
			(size_t)(numTCPClientConnected - num) * sizeof(*TCPClientsConnected));

	if (numTCPClientConnected == 0)
	{
		free(TCPClientsConnected);
		TCPClientsConnected = NULL;
	}
	else
	{
		TCPClientsConnected = (Client *)realloc(TCPClientsConnected, (size_t)numTCPClientConnected * sizeof(*TCPClientsConnected));
	}
}

HWNetSocket *findSockInList(Uint32 addressSock)
{
	int i;
	for (i = 0; i < numTCPClientConnected; ++i)
	{
		if (addressSock == TCPClientsConnected[i].IP)
			return TCPClientsConnected[i].sock;
	}
	return NULL;
}

static int writeAll(HWNetSocket *sock, const void *data, int len)
{
	const Uint8 *bytes = (const Uint8 *)data;
	int written = 0;

	if (!sock || !sock->stream || !data || len < 0)
		return 0;

	while (written < len)
	{
		int result = NET_WriteToStreamSocket(sock->stream, bytes + written, len - written);
		if (result < 0 || NET_GetConnectionStatus(sock->stream) == NET_FAILURE)
			return 0;
		if (result > 0)
			written += result;
		else
			SDL_Delay(1);
	}

	return 1;
}

static int getAndHandlePacket(HWNetSocket *sock, Uint32 address)
{
	unsigned char type = 0;
	Uint8 *packet = NULL;
	unsigned short len = 0;
	int result = getPacket(sock, &type, &packet, &len);
	if (result == 1)
	{
		HandleTCPMessage(address, type, packet, len);
		free(packet);
	}
	return result;
}

void putPacket(Uint32 address, unsigned char msgType, const void *data, unsigned short dataLen)
{
	HWNetSocket *sock;

	if (clientActive)
		sock = clientSock;
	else
		sock = findSockInList(address);

	if (!sock)
		return;

	writeAll(sock, &msgType, (int)sizeof(msgType));
	writeAll(sock, &dataLen, (int)sizeof(dataLen));
	if (dataLen > 0)
		writeAll(sock, data, (int)dataLen);
}

/* Returns 1 when a complete packet is available, 0 when more data is needed, -1 on disconnect/error. */
int getPacket(HWNetSocket *sock, unsigned char *msgType, Uint8 **packetData, unsigned short *packetLen)
{
	Uint8 header[sizeof(unsigned char) + sizeof(unsigned short)];
	int n;
	unsigned short len;
	Uint8 *payload;

	if (!sock || !sock->stream)
		return -1;

	if (NET_GetConnectionStatus(sock->stream) == NET_FAILURE)
		return -1;

	/* SDL3_net is explicitly non-blocking. Accumulate the fixed header first. */
	while (sock->rxLength < sizeof(header))
	{
		n = NET_ReadFromStreamSocket(sock->stream, sock->rxBuffer + sock->rxLength,
			(int)(sizeof(header) - sock->rxLength));
		if (n < 0)
			return -1;
		if (n == 0)
			return 0;
		sock->rxLength += (size_t)n;
	}

	memcpy(header, sock->rxBuffer, sizeof(header));
	len = 0;
	memcpy(&len, header + sizeof(unsigned char), sizeof(len));

	if (sock->rxCapacity < sizeof(header) + (size_t)len)
		return -1;

	while (sock->rxLength < sizeof(header) + (size_t)len)
	{
		n = NET_ReadFromStreamSocket(sock->stream, sock->rxBuffer + sock->rxLength,
			(int)(sizeof(header) + (size_t)len - sock->rxLength));
		if (n < 0)
			return -1;
		if (n == 0)
			return 0;
		sock->rxLength += (size_t)n;
	}

	if (msgType)
		*msgType = sock->rxBuffer[0];
	if (packetLen)
		*packetLen = len;

	if (packetData)
	{
		payload = (Uint8 *)malloc(len ? len : 1);
		if (!payload)
			return -1;
		if (len)
			memcpy(payload, sock->rxBuffer + sizeof(header), len);
		*packetData = payload;
	}

	if (sock->rxLength > sizeof(header) + (size_t)len)
		memmove(sock->rxBuffer, sock->rxBuffer + sizeof(header) + len,
			sock->rxLength - (sizeof(header) + len));
	sock->rxLength -= sizeof(header) + len;

	return 1;
}

#endif
