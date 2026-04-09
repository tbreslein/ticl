/* ticl/allocator.h
 * Version: v0.1.0
 *
 * Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

/* REFERENCES:
 * [interfaces in C](https://terramorpha.github.io/doing-encapsulation-in-c.html)
 * [ryan fleury: untangling lifetimes](https://www.rfleury.com/p/untangling-lifetimes-the-arena-allocator)
 * [magicalbat: i hate malloc and free](https://youtu.be/jgiMagdjA1s?si=uxtKGn8coIbk1nNW)
 * [magicalbat: whats better than one arena](https://youtu.be/xuODcuVR_ZE?si=o-gUHfinAdjiCaeX)
 * [reddit: Implemented a simple Arena allocator](https://www.reddit.com/r/cprogramming/comments/1pk0cu2/new_to_c_my_first_c_project_implemented_a_simple/?utm_source=share&utm_medium=mweb3x&utm_name=mweb3xcss&utm_term=1)
 * [ginger bill: memory allocation strategies](https://www.gingerbill.org/series/memory-allocation-strategies/)
 * [antonz: allocators](https://antonz.org/allocators/)
 * [antonz: interfaces in C](https://antonz.org/interfaces-in-c/)
 * [libcaffeine](https://codeberg.org/SMicucci/libcaffeine)
*/
