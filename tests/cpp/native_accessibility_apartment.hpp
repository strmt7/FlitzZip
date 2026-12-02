#pragma once

#include "test_util.hpp"

#include <objbase.h>

namespace flitzzip_test {

// These clients use the system marshaler on the test thread, independently of the STA that owns the window.
class NativeAccessibilityApartment {
  public:
    NativeAccessibilityApartment() : result_(CoInitializeEx(nullptr, COINIT_MULTITHREADED)) {
        REQUIRE_TRUE(SUCCEEDED(result_) || result_ == RPC_E_CHANGED_MODE);
    }
    ~NativeAccessibilityApartment() {
        if (SUCCEEDED(result_)) {
            CoUninitialize();
        }
    }

  private:
    HRESULT result_;
};

}  // namespace flitzzip_test
