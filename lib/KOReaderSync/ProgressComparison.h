#pragma once

#include <cstdint>

#include "EegoreadPosition.h"

enum class ProgressComparison : uint8_t { LocalAhead, Synchronized, RemoteAhead, Unknown };

enum class RemoteRecordChoice : uint8_t { Primary, Alternate };

ProgressComparison compareProgress(const EegoreadPosition& local, float localPercentage,
                                   const EegoreadPosition& remote, float remotePercentage);

RemoteRecordChoice selectRemoteRecord(const EegoreadPosition& primary, float primaryPercentage,
                                      const EegoreadPosition& alternate, float alternatePercentage);
