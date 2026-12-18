# Score zoom

Smart Fit is the default for scores opened without an explicit Canvas zoom
preference. Select either mode in the status bar zoom menu. To change the
opening mode, use Preferences → Canvas → Default zoom.

- **Smart Fit** uses 60% to 100% zoom. Tall ensembles may require scrolling.
- **Fit All Instruments** can go down to the application's 5% minimum. At
  that limit a very tall system can still exceed a short viewport.

The notation view controller fits one system (the staves played together)
to the available panel height. It starts at the first system with measures,
skipping title frames. It uses the engraved system height and the space
needed above and below for markings, with a 12-pixel inset. The width of
a continuous score does not constrain the zoom. Long lines and instrument
names can still require horizontal scrolling. Hidden staves stay hidden.

Resizing the panel recalculates the fit while the mode is active. Manual
zoom, wheel scrolling, dragging the canvas or using a scrollbar switches to
percentage zoom. Choose a fit mode again to resume automatic resizing.
These settings affect the view only. They leave print layout and score
files unchanged.

## Verification

Run the notation controller tests, then check a solo score, a multi-track
MIDI import and an orchestral score. Resize Instrument Lab with each mode
active. Check that the tempo and lowest staff remain visible when they fit,
that manual scrolling survives a resize, and that a saved page or percentage
preference still applies on opening.

## Manual navigation

Keyboard navigation, wheel, drag and scrollbar movement cancel instrument
fit when the canvas actually moves. Scrolling against a boundary retains
fit. A score with no usable system or a viewport too small for the insets
starts in percentage mode at 100% with ordinary centering.
