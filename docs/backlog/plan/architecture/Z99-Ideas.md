lets consider adding a PIO build script for managing how to include modules and generating the `src\module\ModuleRegistry.h` file.


============

Bluetooth Serial as a control adapter module.

===============
DDP output
automated discovery and adoption of other PLED instances on the local network into 'pheripheral mode'


=================
1d blur overlay?
normalize the exposed identifers between palettes, effects, and overlays

================
update the waveform generator for LFO style nesting

=====================================================================
native platform simulator harness that can 
accept a json file describing 
  the length of the test output pixelview
  the temporal duration of the simulated run
  the palette/effect portion of the rendering pipeline
  
and then
  instantiate and populate up a PicoLED::RenderSegmentState
  instantate a pixelview for output
  calculate the number of timeslices required to simulate =>N
  run the effects pipeline over the pixelview N times
    write the contents of the pixelbuffer out to the in the format: "timestamp|<pixelView as base64 encoded, RRRRGGGGBBBBCCCCWWWW data>"


This harness should not try to instantiate a while 
