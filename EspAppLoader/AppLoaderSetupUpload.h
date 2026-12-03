// SPDX-License-Identifier: MPL-2.0
#pragma once

#include "AppLoaderChannels.h"
#include "AppLoaderCommon.h"

namespace esp_apploader {

class AppLoaderSetupUpload {
public:
  bool active() const { return static_cast<bool>(staged_); }

  // Resolve an interrupted replacement before WTg can boot.
  bool recover() {
    if (SD.exists(kBackupPath)) {
      const bool recovered = SD.exists(kSetupPath)
          ? SD.remove(kBackupPath) : SD.rename(kBackupPath, kSetupPath);
      if (!recovered) return false;
    }
    return !SD.exists(kStagePath) || SD.remove(kStagePath);
  }

  void poll(AppLoaderCmdChannel &serial) {
    if (active() && millis() - lastActivity_ >= 15000UL) {
      abort(serial, "ERR uploadsetup timed out\r\n");
    }
  }

  void begin(const char *argument, bool sdReady, AppLoaderCmdChannel &serial) {
    unsigned long length = 0;
    char option[16] = {};
    char extra = '\0';
    const int fields = argument
        ? sscanf(argument, "%lu %15s %c", &length, option, &extra) : 0;
    replace_ = fields == 2 && strcmp(option, "replace") == 0;
    if ((fields != 1 && !replace_) || length == 0 || length > kMaxBytes) {
      serial.write("ERR usage: uploadsetup <bytes> [replace]\r\n");
      return;
    }
    if (!sdReady || !recover()) {
      serial.write("ERR uploadsetup SD unavailable or recovery failed\r\n");
      return;
    }
    if (!replace_ && SD.exists(kSetupPath)) {
      serial.write("ERR uploadsetup /setup.cfg exists. Use replace to overwrite it.\r\n");
      return;
    }

    staged_ = SD.open(kStagePath, FILE_WRITE);
    if (!staged_) {
      serial.write("ERR uploadsetup could not create staging file\r\n");
      return;
    }
    expectedBytes_ = length;
    receivedBytes_ = 0;
    digestBytes_ = 0;
    lastActivity_ = millis();
    serial.write("OK uploadsetup ready\r\n");
  }

  void receive(const char *command, AppLoaderCmdChannel &serial) {
    if (strcmp(command, "uploadsetup-abort") == 0) {
      abort(serial, "OK uploadsetup aborted\r\n");
      return;
    }
    if (strcmp(command, "uploadsetup-end") == 0) {
      finish(serial);
      return;
    }
    constexpr char hashPrefix[] = "uploadsetup-hash ";
    if (strncmp(command, hashPrefix, sizeof(hashPrefix) - 1) == 0) {
      const char *hex = command + sizeof(hashPrefix) - 1;
      constexpr size_t digestChunk = 16;
      if (digestBytes_ >= sizeof(expectedDigest_) || strlen(hex) != digestChunk * 2 ||
          !decodeHex(hex, expectedDigest_ + digestBytes_, digestChunk)) {
        abort(serial, "ERR uploadsetup invalid SHA-256 chunk\r\n");
        return;
      }
      digestBytes_ += digestChunk;
      lastActivity_ = millis();
      serial.write("OK uploadsetup hash\r\n");
      return;
    }
    constexpr char prefix[] = "uploadsetup-data ";
    if (strncmp(command, prefix, sizeof(prefix) - 1) != 0) {
      serial.write("ERR uploadsetup in progress\r\n");
      return;
    }
    const char *hex = command + sizeof(prefix) - 1;
    const size_t length = strlen(hex);
    const size_t bytes = length / 2;
    uint8_t chunk[64];
    if (digestBytes_ != sizeof(expectedDigest_) || length % 2 || bytes == 0 || bytes > sizeof(chunk) ||
        bytes > expectedBytes_ - receivedBytes_ || !decodeHex(hex, chunk, bytes) ||
        staged_.write(chunk, bytes) != bytes) {
      abort(serial, "ERR uploadsetup invalid chunk or SD write failed\r\n");
      return;
    }
    receivedBytes_ += bytes;
    lastActivity_ = millis();
    serial.write("OK uploadsetup data\r\n");
  }

private:
  static constexpr const char *kSetupPath = "/setup.cfg";
  static constexpr const char *kStagePath = "/setup.cfg.upload";
  static constexpr const char *kBackupPath = "/setup.cfg.upload-backup";
  static constexpr size_t kMaxBytes = 16384;
  File staged_;
  bool replace_ = false;
  size_t expectedBytes_ = 0;
  size_t receivedBytes_ = 0;
  uint32_t lastActivity_ = 0;
  size_t digestBytes_ = 0;
  uint8_t expectedDigest_[32] = {};

  static int hexValue(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
  }

  static bool decodeHex(const char *input, uint8_t *output, size_t bytes) {
    for (size_t i = 0; i < bytes; ++i) {
      const int hi = hexValue(input[2 * i]);
      const int lo = hexValue(input[2 * i + 1]);
      if (hi < 0 || lo < 0) return false;
      output[i] = static_cast<uint8_t>((hi << 4) | lo);
    }
    return true;
  }

  void abort(AppLoaderCmdChannel &serial, const char *message) {
    staged_.close();
    SD.remove(kStagePath);
    serial.write(message);
  }

  bool verifyStage() {
    File input = SD.open(kStagePath, FILE_READ);
    if (!input || input.size() != expectedBytes_) return false;

    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    bool ok = wtgSha256Start(&sha) == 0;
    uint8_t buffer[256];
    for (size_t remaining = expectedBytes_; ok && remaining > 0;) {
      const size_t count = remaining < sizeof(buffer) ? remaining : sizeof(buffer);
      ok = input.read(buffer, count) == count && wtgSha256Update(&sha, buffer, count) == 0;
      remaining -= count;
    }
    uint8_t digest[32];
    ok = ok && wtgSha256Finish(&sha, digest) == 0 &&
         memcmp(digest, expectedDigest_, sizeof(digest)) == 0;
    mbedtls_sha256_free(&sha);
    return ok;
  }

  void finish(AppLoaderCmdChannel &serial) {
    staged_.flush();
    staged_.close();
    if (digestBytes_ != sizeof(expectedDigest_) || receivedBytes_ != expectedBytes_ || !verifyStage()) {
      abort(serial, "ERR uploadsetup byte count or SHA-256 mismatch\r\n");
      return;
    }
    const bool existing = SD.exists(kSetupPath);
    if (existing && (!replace_ || !SD.rename(kSetupPath, kBackupPath))) {
      abort(serial, "ERR uploadsetup could not back up existing /setup.cfg\r\n");
      return;
    }
    if (!SD.rename(kStagePath, kSetupPath)) {
      if (existing && !SD.rename(kBackupPath, kSetupPath)) {
        abort(serial, "ERR uploadsetup install failed; original kept as /setup.cfg.upload-backup\r\n");
      } else {
        abort(serial, "ERR uploadsetup install failed\r\n");
      }
      return;
    }
    if (existing) SD.remove(kBackupPath);
    serial.write("OK uploadsetup saved /setup.cfg\r\n");
  }
};

}  // namespace esp_apploader
