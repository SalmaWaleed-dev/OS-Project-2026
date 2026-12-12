# Visual inventory

The supplied [original WebP](UI_REFERENCE.webp) at 1672 × 941 composite shows four separate windows. Approximate bounds, including the outer one-pixel edge, are (7,7)–(826,461), (847,7)–(1662,461), (7,479)–(826,924), (847,479)–(1662,924). The variations in aspect and margins are small. Use 1440 × 810 as the common canvas.

* Title band 60 high, small double bubble at x=34, text x=89, 3 window buttons trailing. Rail width 250, avatar 90 at (80,96), name centered below, presence row and 5 nav rows with a break before About. Rail and bar near #0b1036, gradient outlined rounded frame. Violet active stripe fades into indigo, white active icons, muted lilac otherwise.
* Home content width 1190. Center logo width 240 height 140 at y=83, pink/lilac wordmark, subtitle and slogan. Centered mode heading at y=439 with luminous rules. Two equal cards centered at x=610 and 1100, y=483–783, gap 46. Purple-magenta Wi-Fi and cyan group silhouettes. Rounded inset bright pills with white arrows. Low contrast navy base (~#03092a), lateral waves violet and blue, mesh and particles in bottom corners.
* Setup retains Home highlight. Outline chevron centered near (329,124), heading at y=155 above subtitle. Username field width 710 at y=270, inset purple profile. Role rules at y=430. Crown blue and entry teal cards at y=474–782. Arc highlights at both edges.
* Chat header 108 below title. Back at x=302, username/status x=370, top right red outlined disconnect, green Active on Local only. Users x=260–594, y=172–792 with footer. Conversation x=614–1420 y=166–653. Input y=662–785, paperclip, text, smile and square send. Incoming #101738, outgoing purple #5d18dc to #3209b0 with blue rim, sender and body white, times lavender. Avatars teal to magenta, gold crown. Chat background has subtle blue shading without the prominent home arcs.

## Palette measurements

The layout notes above use the common logical canvas. These spot samples are sRGB pixels in the original WebP, zero based from its top left. The source is compressed and gradients vary across surfaces.

| Area | Pixel | Color |
|---|---|---|
| Title band | 252,24 | #0d0e44 |
| Sidebar | 46,53 | #0f1041 |
| Active Home | 22,203 and 127,202 | #8623fd and #3613c0 |
| Network card | 280,302 and 445,303 | #210869 and #100f6a |
| Local card | 718,380 | #00324f |
| Host flare | 1089,299 | #013dc1 |
| Chat header | 388,541 | #050928 |
| Users panel | 168,609 | #101445 |
| Conversation | 615,678 | #040d2a |
| Sent bubble | 660,631 | #450ec6 |

## Review method

[compare.sh](compare.sh) crops Home at 820 × 455 from (7,7), Setup at 816 × 455 from (847,7), Network at 820 × 446 from (7,479) and Local at 816 × 446 from (847,479). For inspection it normalizes both images of each pair to 820 × 461. The source quadrants are slightly different shapes. The comparison excludes the outer composite gutters. It does not alter the original WebP or full-size PNGs.

Each row shows the supplied design on the left and an actual window capture on the right. Review the [Windows build under Wine](../docs/screenshots/wine/comparison.png) and [Linux build](../docs/screenshots/comparison.png). See [test results and differences](../docs/TestCases.md). Normal mode starts offline and enables the connected profile and conversation only on successful admission. The network fixture uses Ahmed consistently as the current user, following the reference's own bubble and roster identity.
