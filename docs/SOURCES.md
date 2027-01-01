# Sources

| What | From | Licence | How used |
|---|---|---|---|
| Platform | charlesvestal/fm1-base, hugelton/felucca-bsp | MPL-2.0 | fetched at pinned commits, not in this repo |
| patches/, tools/fetch_platform.sh | substatica/murmur-fm1 | GPL-3.0-only | copied (the script's comments adapted) |
| WATER, VOCKEYS | De-Pattern's Waldorf M firmware | own work | WATER follows water.cpp; VOCKEYS follows the interface in vocoder.h and was rewritten |
| Frequency shifter allpass pair | Olli Niemitalo | published coefficients | coefficients |
| app/bt (Bluetooth audio in), patches/fm1-base/0003, patches/bsp/0002 | fm1-audio-router, maxravedj; on Optimist's stack, Henri David | MPL-2.0 | copied; one link, SBC, one core; bt_receiver_pcm.c is new, its servo after theirs, its light mixer after KARMA (GPL-3.0) |
| app/bt/sbc_dec | Android Open Source Project, Open Interface | Apache-2.0 | copied from fm1-audio-router, unchanged |
| Look of the phone page's plotter | an Instagram post of a pen plotter the maker sent | | idea only |

Ideas only, no code: MTL.ASM 856, Bastl Thyme, norns granchild and concrete, Pladask Baklengs, Red Panda Tensor,
Qu-Bit Nebulae, Croak, Glitchmachines Palindrome 2 (used: a path that moves between four sources, recorded and repeated; not used: loading four separate samples, as the FM-1 has room for one cord of sound, and its large modulation matrix, as TWINE and motion do that by hand), Make Noise Spectraphone,
Beetlecrab Tempera (from general knowledge; no document was read).
