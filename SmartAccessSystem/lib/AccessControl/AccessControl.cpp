#include "AccessControl.h"

AccessControl::AccessControl() : _count(0) {
  clear();
}

void AccessControl::clear() {
  _count = 0;
  for (uint8_t i = 0; i < MAX_CARDS; i++) {
    _used[i] = false;
    for (uint8_t j = 0; j < UID_LEN; j++) _uids[i][j] = 0;
  }
}

bool AccessControl::uidEqual(const uint8_t a[UID_LEN], const uint8_t b[UID_LEN]) {
  for (uint8_t i = 0; i < UID_LEN; i++) {
    if (a[i] != b[i]) return false;
  }
  return true;
}

bool AccessControl::isAuthorized(const uint8_t uid[UID_LEN]) const {
  for (uint8_t i = 0; i < MAX_CARDS; i++) {
    if (_used[i] && uidEqual(_uids[i], uid)) return true;
  }
  return false;
}

uint8_t AccessControl::count() const {
  return _count;
}

bool AccessControl::isUsed(uint8_t index) const {
  if (index >= MAX_CARDS) return false;
  return _used[index];
}

bool AccessControl::getUid(uint8_t index, uint8_t outUid[UID_LEN]) const {
  if (index >= MAX_CARDS) return false;
  if (!_used[index]) return false;
  for (uint8_t j = 0; j < UID_LEN; j++) outUid[j] = _uids[index][j];
  return true;
}

bool AccessControl::addCard(const uint8_t uid[UID_LEN]) {
  // Already exists?
  if (isAuthorized(uid)) return false;

  // Space?
  if (_count >= MAX_CARDS) return false;

  for (uint8_t i = 0; i < MAX_CARDS; i++) {
    if (!_used[i]) {
      for (uint8_t j = 0; j < UID_LEN; j++) _uids[i][j] = uid[j];
      _used[i] = true;
      _count++;
      return true;
    }
  }
  return false;
}

bool AccessControl::removeCard(const uint8_t uid[UID_LEN]) {
  for (uint8_t i = 0; i < MAX_CARDS; i++) {
    if (_used[i] && uidEqual(_uids[i], uid)) {
      _used[i] = false;
      _count--;
      return true;
    }
  }
  return false;
}

bool AccessControl::removeAt(uint8_t index) {
  if (index >= MAX_CARDS) return false;
  if (!_used[index]) return false;
  _used[index] = false;
  _count--;
  return true;
}