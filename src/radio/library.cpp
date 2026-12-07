#include "library.h"
#include <LittleFS.h>
#include <Preferences.h>
#include <esp_partition.h>
#include <memory>
#include <new>
#include <cstring>

namespace {
using namespace RfLibrary;
constexpr char partitionLabel[] = "spiffs"; // Existing, otherwise unused ESP32 filesystem partition.
constexpr char metadataNamespace[] = "fc_rf_library";
constexpr char countKey[] = "slots";
constexpr char tempPath[] = "/rf-slot.tmp";
constexpr uint32_t formatVersion = 1;
bool mounted = false;
uint16_t slots = initialSlots;

// Explicit versioned record; do not persist a C++ bool or pointer representation.
struct Header {
  uint32_t version, count, durationUs, checksum;
  float frequencyMhz, dataRateKbaud, bandwidthKhz, deviationKhz;
  int32_t powerDbm;
  uint8_t agc2, agc1, agc0;
  char name[maxNameBytes + 1];
};
static_assert(sizeof(float) == 4, "RF record requires 32-bit float");
String path(uint16_t slot, uint32_t child = 0) {
  String name = String("/rf-") + slot;
  if (child) name += String("-") + child;
  return name + ".bin";
}
// Parse only canonical library filenames. No user-supplied string is used as a path.
bool readNumber(const char*& p, uint32_t& value) {
  value = 0;
  if (*p < '1' || *p > '9') return false;
  while (*p >= '0' && *p <= '9') {
    const uint32_t digit = *p++ - '0';
    if (value > (UINT32_MAX - digit) / 10) return false;
    value = value * 10 + digit;
  }
  return true;
}
bool address(const char* filename, uint16_t& slot, uint32_t& child) {
  if (!filename) return false;
  if (*filename == '/') ++filename;
  if (strncmp(filename, "rf-", 3)) return false;
  const char* p = filename + 3;
  uint32_t number;
  if (!readNumber(p, number) || number > slots) return false;
  slot = static_cast<uint16_t>(number);
  child = 0;
  if (*p == '-') { ++p; if (!readNumber(p, child)) return false; }
  return strcmp(p, ".bin") == 0;
}
bool validSlot(uint16_t slot) { return slot >= 1 && slot <= slots; }
Result fail(Error error) { return {error, {Rf::Error::None, CC1101::STATUS_OK}}; }
Result guard(uint16_t slot) {
  if (!mounted) return fail(Error::Unavailable);
  if (Rf::busy()) return fail(Error::Busy);
  if (!validSlot(slot)) return fail(Error::Invalid);
  return {};
}
bool blankPartition() {
  const auto* partition = esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
      ESP_PARTITION_SUBTYPE_DATA_SPIFFS, partitionLabel);
  if (!partition) return false;
  uint8_t bytes[512];
  for (size_t offset = 0; offset < partition->size; offset += sizeof(bytes)) {
    const size_t count = min(sizeof(bytes), size_t(partition->size - offset));
    if (esp_partition_read(partition, offset, bytes, count) != ESP_OK) return false;
    for (size_t i = 0; i < count; ++i) if (bytes[i] != 0xff) return false;
    if (offset % 16384 == 0) yield();
  }
  return true;
}
bool validName(const String& name) {
  if (name.length() > maxNameBytes) return false;
  for (size_t i = 0; i < name.length(); ++i)
    if (static_cast<unsigned char>(name[i]) < 32 || name[i] == 127) return false;
  return true;
}
Rf::RawConfig settings(const Header& h) {
  auto c = Rf::rawDefaults();
  c.frequencyMhz = h.frequencyMhz; c.dataRateKbaud = h.dataRateKbaud;
  c.bandwidthKhz = h.bandwidthKhz; c.deviationKhz = h.deviationKhz;
  c.powerDbm = static_cast<int8_t>(h.powerDbm);
  c.agc2 = h.agc2; c.agc1 = h.agc1; c.agc0 = h.agc0;
  return c;
}
bool validHeader(const Header& h, size_t length) {
  return h.version == formatVersion && h.count >= 2 && h.count <= Rf::CaptureLimits::maxPulses &&
    h.durationUs > 0 && h.durationUs <= Rf::CaptureLimits::maxDurationMs * 1000UL &&
    length == sizeof(Header) + h.count * sizeof(int32_t) &&
    h.powerDbm >= -30 && h.powerDbm <= Rf::rawMaxPower() &&
    memchr(h.name, 0, sizeof(h.name)) && validName(String(h.name)) && Rf::validRawConfig(settings(h));
}
// Integrity check over the actual stored bytes (not an authentication mechanism).
uint32_t hashBytes(uint32_t hash, const void* bytes, size_t length) {
  const auto* p = static_cast<const uint8_t*>(bytes);
  for (size_t i = 0; i < length; ++i) { hash ^= p[i]; hash *= 16777619UL; }
  return hash;
}
uint32_t checksum(const Header& header, const int32_t* waveform) {
  Header h;
  memcpy(&h, &header, sizeof(h));
  h.checksum = 0;
  return hashBytes(hashBytes(2166136261UL, &h, sizeof(h)), waveform, h.count * sizeof(int32_t));
}
bool readHeader(File& file, Header& h) {
  return file && file.read(reinterpret_cast<uint8_t*>(&h), sizeof(h)) == sizeof(h) &&
    validHeader(h, file.size());
}
bool readRecord(uint16_t slot, uint32_t child, Header& h, std::unique_ptr<int32_t[]>& waveform) {
  File file = LittleFS.open(path(slot, child).c_str(), FILE_READ);
  if (!readHeader(file, h)) return false;
  waveform.reset(new (std::nothrow) int32_t[h.count]);
  if (!waveform || file.read(reinterpret_cast<uint8_t*>(waveform.get()), h.count * sizeof(int32_t))
      != h.count * sizeof(int32_t)) return false;
  return checksum(h, waveform.get()) == h.checksum &&
    Rf::validWaveform(waveform.get(), h.count, h.durationUs);
}
bool writeRecord(uint16_t slot, uint32_t child, Header& h, const int32_t* waveform) {
  h.checksum = checksum(h, waveform);
  if (LittleFS.exists(tempPath) && !LittleFS.remove(tempPath)) return false;
  File file = LittleFS.open(tempPath, FILE_WRITE);
  if (!file) return false;
  const bool written = file.write(reinterpret_cast<const uint8_t*>(&h), sizeof(h)) == sizeof(h) &&
    file.write(reinterpret_cast<const uint8_t*>(waveform), h.count * sizeof(int32_t)) == h.count * sizeof(int32_t);
  file.flush();
  file.close();
  // Verify persisted bytes before atomic replacement. Never delete the previous slot first.
  File verify = LittleFS.open(tempPath, FILE_READ);
  Header check{};
  bool ok = written && readHeader(verify, check) && memcmp(&h, &check, sizeof(h)) == 0;
  uint32_t hash = 2166136261UL;
  if (ok) {
    check.checksum = 0;
    hash = hashBytes(hash, &check, sizeof(check));
    uint8_t chunk[256];
    size_t remaining = h.count * sizeof(int32_t);
    while (remaining && ok) {
      const size_t n = min(remaining, sizeof(chunk));
      ok = verify.read(chunk, n) == n;
      if (ok) hash = hashBytes(hash, chunk, n);
      remaining -= n;
    }
    ok = ok && hash == h.checksum;
  }
  verify.close();
  if (ok) ok = LittleFS.rename(tempPath, path(slot, child).c_str());
  if (!ok) LittleFS.remove(tempPath);
  return ok;
}
}

bool RfLibrary::begin() {
  if (mounted) return true;
  if (!Rf::rawSupported()) return false;
  // Never automatically format an existing or damaged filesystem.
  if (!LittleFS.begin(false, "/littlefs", 4, partitionLabel)) {
    if (!blankPartition() || !LittleFS.format() || !LittleFS.begin(false, "/littlefs", 4, partitionLabel))
      return false;
  }
  Preferences p;
  if (!p.begin(metadataNamespace, false)) return false;
  slots = p.getUShort(countKey, initialSlots);
  p.end();
  if (slots < initialSlots || slots > maxSlots || slots % 2) return false;
  if (LittleFS.exists(tempPath)) LittleFS.remove(tempPath);
  mounted = true;
  return true;
}
bool RfLibrary::ready() { return mounted; }
uint16_t RfLibrary::slotCount() { return slots; }
namespace {
Slot inspectFile(File& file, uint32_t child) {
  Slot out;
  Header h{};
  if (!readHeader(file, h) || (child && !h.name[0])) { out.damaged = true; return out; }
  out.saved = true; out.revision = h.checksum; out.name = h.name; out.count = h.count; out.durationUs = h.durationUs;
  return out;
}
}
RfLibrary::Slot RfLibrary::inspect(uint16_t slot, uint32_t child) {
  if (!mounted || !validSlot(slot)) return {};
  const auto name = path(slot, child);
  if (!LittleFS.exists(name.c_str())) return {};
  File file = LittleFS.open(name.c_str(), FILE_READ);
  return inspectFile(file, child);
}
bool RfLibrary::visit(Visitor visitor, void* context) {
  if (!mounted || !visitor) return false;
  File root = LittleFS.open("/");
  if (!root || !root.isDirectory()) return false;
  for (File file = root.openNextFile(); file; file = root.openNextFile()) {
    uint16_t slot;
    uint32_t child;
    if (!file.isDirectory() && address(file.name(), slot, child)) {
      const auto record = inspectFile(file, child);
      if (!visitor(slot, child, record, context)) return false;
    }
    file.close();
  }
  return true;
}
namespace {
struct RecordInventory {
  uint16_t parent;
  size_t count = 0;
  uint32_t lastChild = 0;
};
bool inventory(uint16_t slot, uint32_t child, const Slot&, void* context) {
  auto& records = *static_cast<RecordInventory*>(context);
  ++records.count;
  if (slot == records.parent && child > records.lastChild) records.lastChild = child;
  return true;
}
Result saveCapture(uint16_t slot, uint32_t child, uint32_t captureId, const String& name);
}
RfLibrary::Result RfLibrary::expand() {
  const auto allowed = guard(1);
  if (!allowed.ok()) return allowed;
  if (slots >= maxSlots) return fail(Error::Invalid);
  Preferences p;
  if (!p.begin(metadataNamespace, false)) return fail(Error::Storage);
  const uint16_t next = slots + 2;
  const bool ok = p.putUShort(countKey, next) == sizeof(next);
  p.end();
  if (!ok) return fail(Error::Storage);
  slots = next;
  return {};
}
RfLibrary::Result RfLibrary::save(uint16_t slot, uint32_t captureId, bool replace, uint32_t child) {
  const auto allowed = guard(slot);
  if (!allowed.ok()) return allowed;
  const auto previous = inspect(slot, child);
  if ((previous.saved || previous.damaged) && !replace) return fail(Error::Conflict);
  // New child IDs are allocated by addChild, never by an arbitrary save request.
  if (child && !previous.saved) return fail(previous.damaged ? Error::Storage : Error::Empty);
  if (!previous.saved && !previous.damaged) {
    RecordInventory records{slot};
    if (!visit(inventory, &records) || records.count >= maxRecords) return fail(Error::Storage);
  }
  return saveCapture(slot, child, captureId, previous.name);
}
RfLibrary::Result RfLibrary::addChild(uint16_t slot, uint32_t captureId, const String& name) {
  const auto allowed = guard(slot);
  if (!allowed.ok()) return allowed;
  if (name.isEmpty() || !validName(name)) return fail(Error::Invalid);
  RecordInventory records{slot};
  if (!visit(inventory, &records) || records.count >= maxRecords || records.lastChild == UINT32_MAX)
    return fail(Error::Storage);
  return saveCapture(slot, records.lastChild + 1, captureId, name);
}
namespace {
Result saveCapture(uint16_t slot, uint32_t child, uint32_t captureId, const String& name) {
  const auto captured = Rf::captureInfo();
  if (!captureId || captured.id != captureId || captured.status != Rf::CaptureStatus::Complete)
    return fail(Error::Conflict);
  Header h{};
  const auto c = Rf::rawConfig();
  h.version = formatVersion; h.count = captured.count; h.durationUs = captured.durationUs;
  h.frequencyMhz = c.frequencyMhz; h.dataRateKbaud = c.dataRateKbaud;
  h.bandwidthKhz = c.bandwidthKhz; h.deviationKhz = c.deviationKhz; h.powerDbm = c.powerDbm;
  h.agc2 = c.agc2; h.agc1 = c.agc1; h.agc0 = c.agc0;
  memcpy(h.name, name.c_str(), name.length());
  if (!validHeader(h, sizeof(h) + h.count * sizeof(int32_t))) return fail(Error::InvalidSignalConfig);
  std::unique_ptr<int32_t[]> waveform(new (std::nothrow) int32_t[h.count]);
  if (!waveform) return fail(Error::Storage);
  for (size_t i = 0; i < h.count; ++i) waveform[i] = Rf::capturePulse(i);
  if (!Rf::validWaveform(waveform.get(), h.count, h.durationUs)) return fail(Error::InvalidWaveform);
  return writeRecord(slot, child, h, waveform.get()) ? Result{} : fail(Error::Storage);
}
}
RfLibrary::Result RfLibrary::rename(uint16_t slot, const String& name, uint32_t child) {
  const auto allowed = guard(slot);
  if (!allowed.ok()) return allowed;
  if (!validName(name) || (child && name.isEmpty())) return fail(Error::Invalid);
  if (!LittleFS.exists(path(slot, child).c_str())) return fail(Error::Empty);
  Header h{};
  std::unique_ptr<int32_t[]> waveform;
  if (!readRecord(slot, child, h, waveform)) return fail(Error::Storage);
  memset(h.name, 0, sizeof(h.name));
  memcpy(h.name, name.c_str(), name.length());
  return writeRecord(slot, child, h, waveform.get()) ? Result{} : fail(Error::Storage);
}
RfLibrary::Result RfLibrary::clear(uint16_t slot, uint32_t child) {
  const auto allowed = guard(slot);
  if (!allowed.ok()) return allowed;
  const auto name = path(slot, child);
  if (LittleFS.exists(name.c_str()) && !LittleFS.remove(name.c_str())) return fail(Error::Storage);
  return {};
}
RfLibrary::Result RfLibrary::replay(uint16_t slot, uint32_t revision, uint32_t child) {
  const auto allowed = guard(slot);
  if (!allowed.ok()) return allowed;
  if (!LittleFS.exists(path(slot, child).c_str())) return fail(Error::Empty);
  Header h{};
  std::unique_ptr<int32_t[]> waveform;
  if (!readRecord(slot, child, h, waveform)) return fail(Error::Storage);
  if (h.checksum != revision) return fail(Error::Conflict);
  const auto result = Rf::replayWaveform(settings(h), waveform.get(), h.count, h.durationUs);
  return result.ok() ? Result{} : Result{Error::Radio, result};
}
