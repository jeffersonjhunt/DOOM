/* One Off Doom: the port's version and build number, printed at start after id's banner (d_main.c), on the card and
 * on the host. Not id's file: the port's, kept beside d_main.c, its one user.
 *
 * As oocs's releases do (docs/releases.md, "Pre-release versions"): every card handed to anyone has a build number
 * of its own, so two cards with one number are the same card. A later card raises OO_BUILD first, by a one-line
 * commit. A release drops "beta" and takes the next build.
 */
#ifndef __OOBUILD__
#define __OOBUILD__

#define OO_VERSION	"baseline beta"	/* D11, the software baseline (#16) */
#define OO_BUILD	1

#endif
