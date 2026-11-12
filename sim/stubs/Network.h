#pragma once
#include "NetworkUdp.h"
#include "WiFiClient.h"
class NetworkManager {
 public:
  int hostByName(const char*, IPAddress&) { return 0; }
};
extern NetworkManager Network;
