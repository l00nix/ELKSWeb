# Experimental one-GIF welcome pages

The direct browser in this local branch renders the standard HTML image source and dimensions. It has no ELKSWeb-specific GIF palette fix or switch between files. The 640×200 console still scales all images for its pixel aspect. The EGA logo now occupies the requested 160×54 box.

For a temporary test page, copy one candidate's `elksweb.gif` into the same directory as the staged welcome page, using that exact filename. The separate test setup uses relative URLs and `/lib/web/home.htm`. Do not install all three. The two original artwork files in `share` remain as dev17 regression fixtures during the trial. No candidate has been selected for distribution. Older personal pages will continue to load their standard `src`, and the browser will ignore the old custom attributes.

All candidates have a transparent background at 160×54 and use dark blue for ELKS. B uses bright yellow with an ochre edge. C uses solid ochre and D uses black. The same GIF serves every display. WebNX retains its separate artwork and follows its server's display.
