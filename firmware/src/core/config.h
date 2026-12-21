// SPDX-License-Identifier: Apache-2.0
#pragma once

// Messages whose title or text contains one of these get a long triple buzz.
// Not case sensitive. Put your manager, family, "urgent", etc. here.
static const char* const VIP_WORDS[] = {"urgent", "asap"};

// Apps that never buzz (they still show in the inbox). Matched against the iOS bundle id.
static const char* const QUIET_APPS[] = {"com.google.ios.youtube", "com.instagram"};

// Sound, buzz, lights, theme and screen timeout are set on the device's Settings screen.
