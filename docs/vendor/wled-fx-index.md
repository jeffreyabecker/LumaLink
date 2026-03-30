# WLED Effect Index from fx.cpp

Source: `C:\ode\wled\wled00\fx.cpp`
Method used for grouping: `WS2812FX::setupEffectData()` at `fx.cpp:12114`.

## Summary

- Active effect registrations in `setupEffectData()`: 220
- Commented-out legacy declaration not registered: `Police` at `fx.cpp:1507`.
- Group headings and availability notes are taken from comments and preprocessor guards in `setupEffectData()`.

## Grouping cues from setupEffectData

- `fx.cpp:12115-12117`: bootstrap registration for `Solid`; comment says it must be first.
- `fx.cpp:12124`: `// --- 1D non-audio effects ---`
- `fx.cpp:12170`: `#ifdef WLED_ENABLE_GIF` wraps `Image`.
- `fx.cpp:12221`: `// --- 1D audio effects ---`
- `fx.cpp:12247`: `// --- WLEDSR experimental 1D audio enhanced`
- `fx.cpp:12252`: `// --- 2D  effects ---` under `#ifndef WLED_DISABLE_2D`
- `fx.cpp:12265`: `//non audio` marks the split inside the 2D block.
- `fx.cpp:12304`: `#ifndef WLED_DISABLE_PARTICLESYSTEM2D`
- `fx.cpp:12325`: `#ifndef WLED_DISABLE_PARTICLESYSTEM1D`

## Bootstrap (1)

Setup section starts at `fx.cpp:12114`.

- `Solid` - declaration `fx.cpp:180`, registration `fx.cpp:12116`; notes: Must be first in setup.

## 1D non-audio effects (117)

Setup section starts at `fx.cpp:12124`.

- `Blink` - declaration `fx.cpp:222`, registration `fx.cpp:12125`
- `Breathe` - declaration `fx.cpp:448`, registration `fx.cpp:12126`
- `Wipe` - declaration `fx.cpp:315`, registration `fx.cpp:12127`
- `Wipe Random` - declaration `fx.cpp:334`, registration `fx.cpp:12128`
- `Random Colors` - declaration `fx.cpp:376`, registration `fx.cpp:12129`
- `Sweep` - declaration `fx.cpp:324`, registration `fx.cpp:12130`
- `Dynamic` - declaration `fx.cpp:413`, registration `fx.cpp:12131`
- `Colorloop` - declaration `fx.cpp:531`, registration `fx.cpp:12132`
- `Rainbow` - declaration `fx.cpp:549`, registration `fx.cpp:12133`
- `Scan` - declaration `fx.cpp:504`, registration `fx.cpp:12134`
- `Scan Dual` - declaration `fx.cpp:513`, registration `fx.cpp:12135`
- `Fade` - declaration `fx.cpp:464`, registration `fx.cpp:12136`
- `Theater` - declaration `fx.cpp:588`, registration `fx.cpp:12137`
- `Theater Rainbow` - declaration `fx.cpp:598`, registration `fx.cpp:12138`
- `Running` - declaration `fx.cpp:651`, registration `fx.cpp:12139`
- `Saw` - declaration `fx.cpp:660`, registration `fx.cpp:12140`
- `Twinkle` - declaration `fx.cpp:696`, registration `fx.cpp:12141`
- `Dissolve` - declaration `fx.cpp:747`, registration `fx.cpp:12142`
- `Dissolve Rnd` - declaration `fx.cpp:756`, registration `fx.cpp:12143`
- `Sparkle` - declaration `fx.cpp:778`, registration `fx.cpp:12144`
- `Sparkle Dark` - declaration `fx.cpp:799`, registration `fx.cpp:12145`
- `Sparkle+` - declaration `fx.cpp:822`, registration `fx.cpp:12146`
- `Strobe` - declaration `fx.cpp:240`, registration `fx.cpp:12147`
- `Strobe Rainbow` - declaration `fx.cpp:249`, registration `fx.cpp:12148`
- `Strobe Mega` - declaration `fx.cpp:852`, registration `fx.cpp:12149`
- `Blink Rainbow` - declaration `fx.cpp:231`, registration `fx.cpp:12150`
- `Android` - declaration `fx.cpp:895`, registration `fx.cpp:12151`
- `Chase` - declaration `fx.cpp:975`, registration `fx.cpp:12152`
- `Chase Random` - declaration `fx.cpp:984`, registration `fx.cpp:12153`
- `Chase Rainbow` - declaration `fx.cpp:998`, registration `fx.cpp:12154`
- `Chase Flash` - declaration `fx.cpp:1120`, registration `fx.cpp:12155`
- `Chase Flash Rnd` - declaration `fx.cpp:1156`, registration `fx.cpp:12156`
- `Rainbow Runner` - declaration `fx.cpp:1012`, registration `fx.cpp:12157`
- `Colorful` - declaration `fx.cpp:1057`, registration `fx.cpp:12158`
- `Traffic Light` - declaration `fx.cpp:1089`, registration `fx.cpp:12159`
- `Sweep Random` - declaration `fx.cpp:343`, registration `fx.cpp:12160`
- `Chase 2` - declaration `fx.cpp:1165`, registration `fx.cpp:12161`
- `Aurora` - declaration `fx.cpp:5042`, registration `fx.cpp:12162`
- `Stream ☾` - declaration `fx.cpp:1202`, registration `fx.cpp:12163`
- `Scanner` - declaration `fx.cpp:1245`, registration `fx.cpp:12164`
- `Lighthouse` - declaration `fx.cpp:1287`, registration `fx.cpp:12165`
- `Fireworks` - declaration `fx.cpp:1362`, registration `fx.cpp:12166`
- `Rain` - declaration `fx.cpp:1403`, registration `fx.cpp:12167`
- `Tetrix` - declaration `fx.cpp:4067`, registration `fx.cpp:12168`
- `Fire Flicker` - declaration `fx.cpp:1432`, registration `fx.cpp:12169`
- `Gradient` - declaration `fx.cpp:1470`, registration `fx.cpp:12170`
- `Loading` - declaration `fx.cpp:1479`, registration `fx.cpp:12171`
- `Rolling Balls` - declaration `fx.cpp:3240`, registration `fx.cpp:12172`
- `Fairy` - declaration `fx.cpp:1604`, registration `fx.cpp:12174`
- `Two Dots` - declaration `fx.cpp:1517`, registration `fx.cpp:12175`
- `Fairytwinkle` - declaration `fx.cpp:1654`, registration `fx.cpp:12176`
- `Running Dual` - declaration `fx.cpp:642`, registration `fx.cpp:12177`
- `Image` - declaration `fx.cpp:4723`, registration `fx.cpp:12179`; notes: Guarded by WLED_ENABLE_GIF
- `Chase 3` - declaration `fx.cpp:1685`, registration `fx.cpp:12181`
- `Tri Wipe` - declaration `fx.cpp:1766`, registration `fx.cpp:12182`
- `Tri Fade` - declaration `fx.cpp:1810`, registration `fx.cpp:12183`
- `Lightning` - declaration `fx.cpp:2045`, registration `fx.cpp:12184`
- `ICU` - declaration `fx.cpp:1726`, registration `fx.cpp:12185`
- `Multi Comet` - declaration `fx.cpp:1849`, registration `fx.cpp:12186`
- `Multi Comet audio ☾` - declaration `fx.cpp:1905`, registration `fx.cpp:12187`
- `Scanner Dual` - declaration `fx.cpp:1255`, registration `fx.cpp:12188`
- `Stream 2 ☾` - declaration `fx.cpp:1939`, registration `fx.cpp:12189`
- `Oscillate` - declaration `fx.cpp:2001`, registration `fx.cpp:12190`
- `Pride 2015` - declaration `fx.cpp:2091`, registration `fx.cpp:12191`
- `Juggle` - declaration `fx.cpp:2176`, registration `fx.cpp:12192`
- `Palette` - declaration `fx.cpp:2195`, registration `fx.cpp:12193`
- `Fire 2012` - declaration `fx.cpp:2288`, registration `fx.cpp:12194`
- `Colorwaves` - declaration `fx.cpp:2339`, registration `fx.cpp:12195`
- `Bpm` - declaration `fx.cpp:2355`, registration `fx.cpp:12196`
- `Fill Noise` - declaration `fx.cpp:2371`, registration `fx.cpp:12197`
- `Noise 1` - declaration `fx.cpp:2395`, registration `fx.cpp:12198`
- `Noise 2` - declaration `fx.cpp:2416`, registration `fx.cpp:12199`
- `Noise 3` - declaration `fx.cpp:2440`, registration `fx.cpp:12200`
- `Noise 4` - declaration `fx.cpp:2455`, registration `fx.cpp:12201`
- `Colortwinkles` - declaration `fx.cpp:2514`, registration `fx.cpp:12202`
- `Lake` - declaration `fx.cpp:2536`, registration `fx.cpp:12203`
- `Meteor` - declaration `fx.cpp:2611`, registration `fx.cpp:12204`
- `Meteor Smooth` - declaration `fx.cpp:2616`, registration `fx.cpp:12205`
- `Railway` - declaration `fx.cpp:2648`, registration `fx.cpp:12206`
- `Ripple` - declaration `fx.cpp:2740`, registration `fx.cpp:12207`
- `Twinklefox` - declaration `fx.cpp:2892`, registration `fx.cpp:12208`
- `Twinklecat` - declaration `fx.cpp:2899`, registration `fx.cpp:12209`
- `Halloween Eyes` - declaration `fx.cpp:2962`, registration `fx.cpp:12210`
- `Solid Pattern` - declaration `fx.cpp:2984`, registration `fx.cpp:12211`
- `Solid Pattern Tri` - declaration `fx.cpp:3010`, registration `fx.cpp:12212`
- `Spots` - declaration `fx.cpp:3051`, registration `fx.cpp:12213`
- `Spots Fade` - declaration `fx.cpp:3062`, registration `fx.cpp:12214`
- `Glitter` - declaration `fx.cpp:3318`, registration `fx.cpp:12215`
- `Candle` - declaration `fx.cpp:3540`, registration `fx.cpp:12216`
- `Fireworks Starburst` - declaration `fx.cpp:3709`, registration `fx.cpp:12217`
- `Fireworks 1D` - declaration `fx.cpp:3855`, registration `fx.cpp:12218`
- `Bouncing Balls` - declaration `fx.cpp:3142`, registration `fx.cpp:12219`
- `Sinelon` - declaration `fx.cpp:3285`, registration `fx.cpp:12220`
- `Sinelon Dual` - declaration `fx.cpp:3291`, registration `fx.cpp:12221`
- `Sinelon Rainbow` - declaration `fx.cpp:3297`, registration `fx.cpp:12222`
- `Popcorn ☾` - declaration `fx.cpp:3451`, registration `fx.cpp:12223`
- `Drip ☾` - declaration `fx.cpp:3976`, registration `fx.cpp:12224`
- `Plasma` - declaration `fx.cpp:4093`, registration `fx.cpp:12225`
- `Percent` - declaration `fx.cpp:4146`, registration `fx.cpp:12226`
- `Ripple Rainbow` - declaration `fx.cpp:2759`, registration `fx.cpp:12227`
- `Heartbeat` - declaration `fx.cpp:4179`, registration `fx.cpp:12228`
- `Pacifica` - declaration `fx.cpp:4296`, registration `fx.cpp:12229`
- `Candle Multi` - declaration `fx.cpp:3547`, registration `fx.cpp:12230`
- `Solid Glitter` - declaration `fx.cpp:3328`, registration `fx.cpp:12231`
- `Sunrise` - declaration `fx.cpp:4350`, registration `fx.cpp:12232`
- `Phased` - declaration `fx.cpp:4385`, registration `fx.cpp:12233`
- `Twinkleup` - declaration `fx.cpp:4408`, registration `fx.cpp:12234`
- `Noise Pal` - declaration `fx.cpp:4447`, registration `fx.cpp:12235`
- `Sine` - declaration `fx.cpp:4469`, registration `fx.cpp:12236`
- `Phased Noise` - declaration `fx.cpp:4391`, registration `fx.cpp:12237`
- `Flow` - declaration `fx.cpp:4507`, registration `fx.cpp:12238`
- `Chunchun` - declaration `fx.cpp:4534`, registration `fx.cpp:12239`
- `Dancing Shadows` - declaration `fx.cpp:4683`, registration `fx.cpp:12240`
- `Washing Machine` - declaration `fx.cpp:4702`, registration `fx.cpp:12241`
- `Blends` - declaration `fx.cpp:4750`, registration `fx.cpp:12243`
- `TV Simulator` - declaration `fx.cpp:4879`, registration `fx.cpp:12244`
- `Dynamic Smooth` - declaration `fx.cpp:426`, registration `fx.cpp:12245`

## 1D audio effects (29)

Setup section starts at `fx.cpp:12247`.

- `Pixels` - declaration `fx.cpp:7809`, registration `fx.cpp:12248`
- `Pixelwave` - declaration `fx.cpp:7666`, registration `fx.cpp:12249`
- `Party jerk` - declaration `fx.cpp:2152`, registration `fx.cpp:12250`
- `Juggles` - declaration `fx.cpp:7486`, registration `fx.cpp:12251`
- `Matripix ☾` - declaration `fx.cpp:7538`, registration `fx.cpp:12252`
- `Gravimeter ☾` - declaration `fx.cpp:7465`, registration `fx.cpp:12253`
- `Plasmoid` - declaration `fx.cpp:7708`, registration `fx.cpp:12254`
- `Puddles` - declaration `fx.cpp:7783`, registration `fx.cpp:12255`
- `Midnoise` - declaration `fx.cpp:7573`, registration `fx.cpp:12256`
- `Noisemeter` - declaration `fx.cpp:7634`, registration `fx.cpp:12257`
- `Freqwave` - declaration `fx.cpp:8186`, registration `fx.cpp:12258`
- `Freqmatrix` - declaration `fx.cpp:8074`, registration `fx.cpp:12259`
- `Waterfall` - declaration `fx.cpp:8363`, registration `fx.cpp:12261`
- `Freqpixels` - declaration `fx.cpp:8108`, registration `fx.cpp:12262`
- `Noisefire` - declaration `fx.cpp:7602`, registration `fx.cpp:12264`
- `Puddlepeak` - declaration `fx.cpp:7752`, registration `fx.cpp:12265`
- `Noisemove` - declaration `fx.cpp:8269`, registration `fx.cpp:12266`
- `Perlin Move` - declaration `fx.cpp:5063`, registration `fx.cpp:12268`
- `Ripple Peak` - declaration `fx.cpp:7188`, registration `fx.cpp:12269`
- `Freqmap` - declaration `fx.cpp:8022`, registration `fx.cpp:12271`
- `Gravcenter` - declaration `fx.cpp:7336`, registration `fx.cpp:12272`
- `Gravcentric` - declaration `fx.cpp:7387`, registration `fx.cpp:12273`
- `Gravfreq ☾` - declaration `fx.cpp:8240`, registration `fx.cpp:12274`
- `DJ Light` - declaration `fx.cpp:7979`, registration `fx.cpp:12275`
- `Blurz Plus ☾` - declaration `fx.cpp:7913`, registration `fx.cpp:12277`
- `Flow Stripe` - declaration `fx.cpp:5104`, registration `fx.cpp:12279`
- `Wavesins` - declaration `fx.cpp:5081`, registration `fx.cpp:12281`
- `Rocktaves` - declaration `fx.cpp:8309`, registration `fx.cpp:12282`
- `Shimmer` - declaration `fx.cpp:5177`, registration `fx.cpp:12283`

## WLEDSR experimental 1D audio enhanced (3)

Setup section starts at `fx.cpp:12285`.

- `Popcorn audio ☾` - declaration `fx.cpp:3454`, registration `fx.cpp:12286`
- `Fw Starburst audio ☾` - declaration `fx.cpp:3712`, registration `fx.cpp:12287`
- `Fireworks audio ☾` - declaration `fx.cpp:1365`, registration `fx.cpp:12288`

## 2D effects (11)

Setup section starts at `fx.cpp:12290`.

- `Spaceships` - declaration `fx.cpp:6600`, registration `fx.cpp:12292`; notes: Available when 2D effects are enabled
- `Crazy Bees` - declaration `fx.cpp:6675`, registration `fx.cpp:12293`; notes: Available when 2D effects are enabled
- `Ghost Rider` - declaration `fx.cpp:6765`, registration `fx.cpp:12294`; notes: Available when 2D effects are enabled
- `Blobs` - declaration `fx.cpp:6873`, registration `fx.cpp:12295`; notes: Available when 2D effects are enabled
- `Scrolling Text` - declaration `fx.cpp:7008`, registration `fx.cpp:12296`; notes: Available when 2D effects are enabled
- `Drift Rose` - declaration `fx.cpp:7047`, registration `fx.cpp:12297`; notes: Available when 2D effects are enabled
- `Distortion Waves` - declaration `fx.cpp:8738`, registration `fx.cpp:12298`; notes: Available when 2D effects are enabled
- `GEQ ☾` - declaration `fx.cpp:8491`, registration `fx.cpp:12300`; notes: audio; Available when 2D effects are enabled
- `Noise2D` - declaration `fx.cpp:6238`, registration `fx.cpp:12302`; notes: Available when 2D effects are enabled
- `Firenoise` - declaration `fx.cpp:5458`, registration `fx.cpp:12304`; notes: Available when 2D effects are enabled
- `Squared Swirl` - declaration `fx.cpp:6460`, registration `fx.cpp:12305`; notes: Available when 2D effects are enabled

## 2D non-audio effects (28)

Setup section starts at `fx.cpp:12307`.

- `DNA` - declaration `fx.cpp:5320`, registration `fx.cpp:12308`; notes: Available when 2D effects are enabled
- `Matrix` - declaration `fx.cpp:6156`, registration `fx.cpp:12309`; notes: Available when 2D effects are enabled
- `Metaballs` - declaration `fx.cpp:6215`, registration `fx.cpp:12310`; notes: Available when 2D effects are enabled
- `Funky Plank` - declaration `fx.cpp:8546`, registration `fx.cpp:12311`; notes: audio; Available when 2D effects are enabled
- `Pulser` - declaration `fx.cpp:6388`, registration `fx.cpp:12313`; notes: Available when 2D effects are enabled
- `Drift` - declaration `fx.cpp:5423`, registration `fx.cpp:12315`; notes: Available when 2D effects are enabled
- `Waverly ☾` - declaration `fx.cpp:7281`, registration `fx.cpp:12316`; notes: audio; Available when 2D effects are enabled
- `Sun Radiation` - declaration `fx.cpp:6514`, registration `fx.cpp:12317`; notes: Available when 2D effects are enabled
- `Colored Bursts` - declaration `fx.cpp:5275`, registration `fx.cpp:12318`; notes: Available when 2D effects are enabled
- `Julia` - declaration `fx.cpp:6038`, registration `fx.cpp:12319`; notes: Available when 2D effects are enabled
- `Game Of Life` - declaration `fx.cpp:5756`, registration `fx.cpp:12321`; notes: Available when 2D effects are enabled
- `Tartan` - declaration `fx.cpp:6554`, registration `fx.cpp:12322`; notes: Available when 2D effects are enabled
- `Polar Lights` - declaration `fx.cpp:6360`, registration `fx.cpp:12323`; notes: Available when 2D effects are enabled
- `Swirl` - declaration `fx.cpp:7232`, registration `fx.cpp:12324`; notes: audio; Available when 2D effects are enabled
- `Lissajous ☾` - declaration `fx.cpp:6080`, registration `fx.cpp:12325`; notes: Available when 2D effects are enabled
- `Frizzles` - declaration `fx.cpp:5485`, registration `fx.cpp:12326`; notes: Available when 2D effects are enabled
- `Plasma Ball` - declaration `fx.cpp:6281`, registration `fx.cpp:12327`; notes: Available when 2D effects are enabled
- `Hiphotic` - declaration `fx.cpp:5903`, registration `fx.cpp:12329`; notes: Available when 2D effects are enabled
- `Sindots` - declaration `fx.cpp:6418`, registration `fx.cpp:12330`; notes: Available when 2D effects are enabled
- `DNA Spiral` - declaration `fx.cpp:5368`, registration `fx.cpp:12331`; notes: Available when 2D effects are enabled
- `Black Hole` - declaration `fx.cpp:5221`, registration `fx.cpp:12332`; notes: Available when 2D effects are enabled
- `Soap` - declaration `fx.cpp:8864`, registration `fx.cpp:12333`; notes: Available when 2D effects are enabled
- `Octopus` - declaration `fx.cpp:8952`, registration `fx.cpp:12334`; notes: Available when 2D effects are enabled
- `Waving Cell` - declaration `fx.cpp:8977`, registration `fx.cpp:12335`; notes: Available when 2D effects are enabled
- `Snow Fall ☾` - declaration `fx.cpp:5883`, registration `fx.cpp:12336`; notes: Available when 2D effects are enabled
- `Akemi` - declaration `fx.cpp:8653`, registration `fx.cpp:12338`; notes: audio; Available when 2D effects are enabled
- `GEQ 3D ☾` - declaration `fx.cpp:9124`, registration `fx.cpp:12340`; notes: audio; Available when 2D effects are enabled
- `Paintbrush ☾` - declaration `fx.cpp:9203`, registration `fx.cpp:12342`; notes: audio; Available when 2D effects are enabled

## 2D particle system effects (16)

Setup section starts at `fx.cpp:12307`.

- `PS Volcano` - declaration `fx.cpp:9537`, registration `fx.cpp:12345`; notes: Available when 2D effects are enabled; Available when 2D particle system is enabled
- `PS Fire` - declaration `fx.cpp:9643`, registration `fx.cpp:12346`; notes: Available when 2D effects are enabled; Available when 2D particle system is enabled
- `PS Fireworks` - declaration `fx.cpp:9463`, registration `fx.cpp:12347`; notes: Available when 2D effects are enabled; Available when 2D particle system is enabled
- `PS Vortex` - declaration `fx.cpp:9319`, registration `fx.cpp:12348`; notes: Available when 2D effects are enabled; Available when 2D particle system is enabled
- `PS Fuzzy Noise` - declaration `fx.cpp:9932`, registration `fx.cpp:12349`; notes: Available when 2D effects are enabled; Available when 2D particle system is enabled
- `PS Ballpit` - declaration `fx.cpp:9717`, registration `fx.cpp:12350`; notes: Available when 2D effects are enabled; Available when 2D particle system is enabled
- `PS Box` - declaration `fx.cpp:9870`, registration `fx.cpp:12351`; notes: Available when 2D effects are enabled; Available when 2D particle system is enabled
- `PS Attractor` - declaration `fx.cpp:10137`, registration `fx.cpp:12352`; notes: 872 bytes; Available when 2D effects are enabled; Available when 2D particle system is enabled
- `PS Impact` - declaration `fx.cpp:10040`, registration `fx.cpp:12353`; notes: Available when 2D effects are enabled; Available when 2D particle system is enabled
- `PS Waterfall` - declaration `fx.cpp:9789`, registration `fx.cpp:12354`; notes: Available when 2D effects are enabled; Available when 2D particle system is enabled
- `PS Spray` - declaration `fx.cpp:10222`, registration `fx.cpp:12355`; notes: Available when 2D effects are enabled; Available when 2D particle system is enabled
- `PS GEQ 2D` - declaration `fx.cpp:10296`, registration `fx.cpp:12356`; notes: Available when 2D effects are enabled; Available when 2D particle system is enabled
- `PS GEQ Nova` - declaration `fx.cpp:10368`, registration `fx.cpp:12357`; notes: Available when 2D effects are enabled; Available when 2D particle system is enabled
- `PS Ghost Rider` - declaration `fx.cpp:10448`, registration `fx.cpp:12358`; notes: Available when 2D effects are enabled; Available when 2D particle system is enabled
- `PS Blobs` - declaration `fx.cpp:10525`, registration `fx.cpp:12359`; notes: Available when 2D effects are enabled; Available when 2D particle system is enabled
- `PS Galaxy` - declaration `fx.cpp:10624`, registration `fx.cpp:12360`; notes: Available when 2D effects are enabled; Available when 2D particle system is enabled

## 1D particle system effects (15)

Setup section starts at `fx.cpp:12307`.

- `PS DripDrop` - declaration `fx.cpp:10735`, registration `fx.cpp:12365`; notes: Available when 1D particle system is enabled
- `PS Pinball` - declaration `fx.cpp:10843`, registration `fx.cpp:12366`; notes: potential replacement for: bouncing balls, rollingballs, popcorn; Available when 1D particle system is enabled
- `PS Dancing Shadows` - declaration `fx.cpp:10963`, registration `fx.cpp:12367`; notes: Available when 1D particle system is enabled
- `PS Fireworks 1D` - declaration `fx.cpp:11082`, registration `fx.cpp:12368`; notes: Available when 1D particle system is enabled
- `PS Sparkler` - declaration `fx.cpp:11154`, registration `fx.cpp:12369`; notes: Available when 1D particle system is enabled
- `PS Hourglass` - declaration `fx.cpp:11281`, registration `fx.cpp:12370`; notes: Available when 1D particle system is enabled
- `PS Spray 1D` - declaration `fx.cpp:11333`, registration `fx.cpp:12371`; notes: Available when 1D particle system is enabled
- `PS 1D Balance` - declaration `fx.cpp:11414`, registration `fx.cpp:12372`; notes: Available when 1D particle system is enabled
- `PS Chase` - declaration `fx.cpp:11509`, registration `fx.cpp:12373`; notes: Available when 1D particle system is enabled
- `PS Starburst` - declaration `fx.cpp:11569`, registration `fx.cpp:12374`; notes: Available when 1D particle system is enabled
- `PS GEQ 1D` - declaration `fx.cpp:11643`, registration `fx.cpp:12375`; notes: Available when 1D particle system is enabled
- `PS Fire 1D` - declaration `fx.cpp:11709`, registration `fx.cpp:12376`; notes: Available when 1D particle system is enabled
- `PS Sonic Stream` - declaration `fx.cpp:11812`, registration `fx.cpp:12377`; notes: Available when 1D particle system is enabled
- `PS Sonic Boom` - declaration `fx.cpp:11903`, registration `fx.cpp:12378`; notes: Available when 1D particle system is enabled
- `PS Springy` - declaration `fx.cpp:12071`, registration `fx.cpp:12379`; notes: Available when 1D particle system is enabled