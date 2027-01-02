# dev18 logo comparison

The direct browser in this local branch renders the standard HTML image source and dimensions. It has no ELKSWeb-specific GIF palette fix or switch between files. The 640×200 console still scales all images for its pixel aspect. The EGA logo now occupies the requested 160×54 box.

D is the selected `share/elksweb.gif`. The other variants are test fixtures. The previous opaque logos live under `image/tests/legacy`. Older personal pages will continue to load their standard `src`, and the browser will ignore the old custom attributes.

All candidates have a transparent background at 160×54 and use dark blue for ELKS. B uses bright yellow with an ochre edge. C uses solid ochre and D uses black. The same GIF serves every display. WebNX retains its separate artwork and follows its server's display.
