// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "apps/apps.h"

#include "apps/focus.h"
#include "apps/welcome.h"

// In the order of Page (ui/app.h).
static const App* const BY_PAGE[] = {
    &homeApp,  &appsApp,  &inboxApp,   &agentsApp, &remoteApp, &recorderApp, &filesApp, &petApp,
    &playApp,  &settingsApp, &calcApp, &focusApp,  &scriptsApp, &wifiApp,    &runnerApp, &clockApp,
    &todoApp,  &notesApp, &spendApp,   &weatherApp, &cardsApp, &torchApp, &computerApp,
};
static_assert(sizeof(BY_PAGE) / sizeof(*BY_PAGE) == PAGE_COUNT, "every Page needs its app here");

const Apps APPS_LIST = {BY_PAGE, welcomeActive, welcomeKey, focusRunning, runnerOpen, runnerPoll, filesShow};
