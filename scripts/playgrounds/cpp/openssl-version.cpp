#!/usr/bin/env -S cxx_execute

import std;
import openssl;
import opencv4;

int main() {
    std::println("{}", OpenSSL_version(OPENSSL_VERSION));
}

