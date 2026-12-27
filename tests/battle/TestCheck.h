#pragma once

#include <cstdlib>
#include <iostream>

// 测试表达式包含实际出牌等操作，Release 构建也必须执行。
#define CHECK(expression)                                                       \
  do {                                                                          \
    if (!(expression)) {                                                        \
      std::cerr << __FILE__ << ":" << __LINE__ << "  " << #expression << '\n'; \
      std::exit(EXIT_FAILURE);                                                  \
    }                                                                           \
  } while (false)
