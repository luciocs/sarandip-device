// SPDX-License-Identifier: Apache-2.0
// Host test for the reply emotion (tag + keyword match). No Arduino.
//   g++ -std=c++17 -Wall -Wextra -Werror -Iinclude test/test_emotion.cpp -o /tmp/test_emotion && /tmp/test_emotion
#include "emotion.h"

#include <stdio.h>

static int g_fail = 0;
static void expect(bool cond, const char *msg) {
  if (cond) return;
  fprintf(stderr, "FAIL %s\n", msg);
  g_fail++;
}

int main() {
  expect(emoFromTag("happy") == EMO_HAPPY, "tag happy");
  expect(emoFromTag("HAPPY") == EMO_HAPPY, "tag upper case");
  expect(emoFromTag("laughing") == EMO_HAPPY, "tag laughing");
  expect(emoFromTag("neutral") == EMO_NONE, "tag neutral");
  expect(emoFromTag("") == EMO_NONE && emoFromTag(nullptr) == EMO_NONE, "tag empty/null");
  expect(emoFromText("Obrigada pela ajuda!") == EMO_HAPPY, "obrigada");
  expect(emoFromText("OBRIGADO") == EMO_HAPPY, "OBRIGADO upper");
  expect(emoFromText("Valeu, at\xC3\xA9 mais") == EMO_HAPPY, "valeu");
  expect(emoFromText("De nada!") == EMO_HAPPY, "de nada");
  expect(emoFromText("hahaha que engra\xC3\xA7" "ado") == EMO_HAPPY, "haha");
  expect(emoFromText("kkkk") == EMO_HAPPY, "kkk");
  expect(emoFromText("\xC3\x93timo, combinado") == EMO_HAPPY, "Otimo with accent and capital");
  expect(emoFromText("Que bom que deu certo") == EMO_HAPPY, "que bom");
  expect(emoFromText("Thank you so much") == EMO_HAPPY, "thank");
  expect(emoFromText("You're welcome") == EMO_HAPPY, "welcome");
  expect(emoFromText("I'm glad it works") == EMO_HAPPY, "glad");
  expect(emoFromText("A reuni\xC3\xA3o \xC3\xA9 \xC3\xA0s tr\xC3\xAAs") == EMO_NONE, "plain sentence");
  expect(emoFromText("Sua reserva da sala 4 foi cancelada") == EMO_NONE, "plain sentence 2");
  expect(emoFromText("") == EMO_NONE && emoFromText(nullptr) == EMO_NONE, "text empty/null");
  expect(emoHas("abc", "") == false, "empty needle");
  if (g_fail) { fprintf(stderr, "%d failed\n", g_fail); return 1; }
  printf("ok\n");
  return 0;
}
