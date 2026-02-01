#ifndef ACCESS_CONTROL_H
#define ACCESS_CONTROL_H

#include <Arduino.h>

class AccessControl {
public:
  static constexpr uint8_t MAX_CARDS = 4;
  static constexpr uint8_t UID_LEN   = 4;

  AccessControl();

  void clear();

  bool isAuthorized(const uint8_t uid[UID_LEN]) const;

  // Adds if not exists and space available
  bool addCard(const uint8_t uid[UID_LEN]);

  // Removes by UID match
  bool removeCard(const uint8_t uid[UID_LEN]);

  // --- New: list/remove UI support ---
  uint8_t count() const;
  bool isUsed(uint8_t index) const;
  bool getUid(uint8_t index, uint8_t outUid[UID_LEN]) const;
  bool removeAt(uint8_t index);

private:
  uint8_t _uids[MAX_CARDS][UID_LEN];
  bool    _used[MAX_CARDS];
  uint8_t _count;

  static bool uidEqual(const uint8_t a[UID_LEN], const uint8_t b[UID_LEN]);
};

#endif