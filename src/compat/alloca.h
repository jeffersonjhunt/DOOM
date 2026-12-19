/* OO-2: oocc has no alloca. id uses it for scratch space that lasts until the function returns, in r_data.c and
   w_wad.c. Declared here so the code compiles; how it is provided on the OO-2 is D2's second pull request. */
#include <stddef.h>
void *alloca (size_t size);
