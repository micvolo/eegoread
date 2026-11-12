# Third-party notices

CrossPoint-derived code retains the root MIT license. Embedded FreeInk sources
retain `freeink-sdk/LICENSE` and `freeink-sdk/NOTICE`. Other dependencies retain
their own license files. The notices below apply specifically to chess artwork.

## Chess pieces

The piece artwork embedded in `src/activities/chess/ChessPieces.h` is adapted
from Colin M. L. Burnett's (Cburnett) chess pieces on Wikimedia Commons, used
under [Creative Commons Attribution-ShareAlike 3.0 Unported](https://creativecommons.org/licenses/by-sa/3.0/).
The adapted artwork is distributed under that same license, separately from
the surrounding MIT-licensed software.

Sources, light and dark variants:

| Piece | Light | Dark |
| --- | --- | --- |
| King | [Chess klt45.svg](https://commons.wikimedia.org/wiki/File:Chess_klt45.svg) | [Chess kdt45.svg](https://commons.wikimedia.org/wiki/File:Chess_kdt45.svg) |
| Queen | [Chess qlt45.svg](https://commons.wikimedia.org/wiki/File:Chess_qlt45.svg) | [Chess qdt45.svg](https://commons.wikimedia.org/wiki/File:Chess_qdt45.svg) |
| Rook | [Chess rlt45.svg](https://commons.wikimedia.org/wiki/File:Chess_rlt45.svg) | [Chess rdt45.svg](https://commons.wikimedia.org/wiki/File:Chess_rdt45.svg) |
| Bishop | [Chess blt45.svg](https://commons.wikimedia.org/wiki/File:Chess_blt45.svg) | [Chess bdt45.svg](https://commons.wikimedia.org/wiki/File:Chess_bdt45.svg) |
| Knight | [Chess nlt45.svg](https://commons.wikimedia.org/wiki/File:Chess_nlt45.svg) | [Chess ndt45.svg](https://commons.wikimedia.org/wiki/File:Chess_ndt45.svg) |
| Pawn | [Chess plt45.svg](https://commons.wikimedia.org/wiki/File:Chess_plt45.svg) | [Chess pdt45.svg](https://commons.wikimedia.org/wiki/File:Chess_pdt45.svg) |

Changes: PNG renders resized to 56 pixels, thresholded into 1-bit ink masks,
and paired with expanded silhouette masks for contrast on hatched squares.
`scripts/generate-chess-pieces.py` performs this conversion. Attribution does
not imply the original artist endorses eegoread.
