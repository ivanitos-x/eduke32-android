// Keep calls from this DSO bound to its own state while retaining the legacy ABI.
#if defined(__ELF__)
#define COLMATCH_ENTRY __attribute__((visibility("protected")))
#endif
#define COLMATCH_CLIENT_VALIDATE_LIMIT 1
#include "colmatch_client.inc"
