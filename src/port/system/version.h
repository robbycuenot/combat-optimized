/* the version players see under SETTINGS, ABOUT and UPDATE, 0.PORT_MINOR.PORT_REPAIR. The only place it is written: change it for every build
   that is given to anyone */
#pragma once
#define PORT_MINOR 93
#define PORT_REPAIR 0
#define PORT_WORDS_(x) #x
#define PORT_WORDS(x) PORT_WORDS_(x)
#define PORT_VERSION "0." PORT_WORDS(PORT_MINOR) "." PORT_WORDS(PORT_REPAIR)
#define PORT_BUILD (PORT_MINOR * 100 + PORT_REPAIR) /* what the updater compares; make_update.py calculates it in the same way */
