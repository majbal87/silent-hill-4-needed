/* Empty on purpose. The Xbox sources of zlib, libpng and the JPEG library ask for a file of this name (libs/xbox/D3DX8/segments.h), which puts their code into a section of its own, as the Xbox program has it.
   On the PC everything stands in the common sections, so this file, which the compiler finds first, says nothing. */
