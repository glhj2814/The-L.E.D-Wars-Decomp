# Licence and credits

## The game
*The L.E.D. Wars* (1997) was developed by Larian Studios and published by Ionos; the program names Arrakis N.V. as copyright holder. The game, its name, code, art, films, sounds and music belong to their owners. None of them
are included here, and nothing in this file gives any right to them. You need your own copy. A `ledwars.exe` that you build contains code translated from your
copy: keep it to yourself.

This is an unofficial fan project. It is not connected with, or approved by, Larian Studios, Ionos, Arrakis N.V. or anyone named below.

All rights and credit for *The L.E.D. Wars* belong to its creators: **Larian Studios** (developer), **Ionos** (publisher), and **Arrakis N.V.** (copyright notice) — including Swen Vincke (project leader &amp; programming), Stefaan Decorte (editor programming), Piet Dierickx, Kurt Huyghe, Tom Hendrickx, Luc Pollet (artwork), and Kirill Pokrovsky (music). Full credits are inside the game.

## This project: MIT License
Copyright (c) 2026 [glhj2814](https://github.com/glhj2814)

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

**What "the Software" means here:** the project's own work in this repository, which is the native layer, the launcher, the translator, the tools, the tests and
the notes. It does not cover the original game, or anything made from it on your PC, such as a finished `ledwars.exe` or HD art. Those stay with the owners of
the game and are not ours to license.

## Tools used to make it
None of these are included in this repository. Each stays under its own licence.

| Tool | Made by | Licence | Used for |
|---|---|---|---|
| [Ghidra](https://github.com/NationalSecurityAgency/ghidra) | National Security Agency | Apache-2.0 | studying the original program |
| [Vulkan-Headers](https://github.com/KhronosGroup/Vulkan-Headers) 1.3.304, in `third_party/vulkan` | The Khronos Group | Apache-2.0 (some files Apache-2.0 or MIT) | the Vulkan renderer |
| [DirectX Shader Compiler](https://github.com/microsoft/DirectXShaderCompiler) | Microsoft, LLVM contributors | University of Illinois/NCSA | makes the Vulkan shaders in `src/spirv.h`; not included |
| [Capstone](https://www.capstone-engine.org/) | Nguyen Anh Quynh and contributors | BSD-3-Clause | reading machine code in the translator |
| [Python](https://www.python.org/) | Python Software Foundation and contributors | PSF-2.0 | translator, tools and tests |
| [Visual C++ and the Windows SDK](https://visualstudio.microsoft.com/) | Microsoft | Microsoft licence terms | compiling |
| [CMake](https://github.com/Kitware/CMake) | Kitware and contributors | BSD-3-Clause | building |
| [Ninja](https://github.com/ninja-build/ninja) | Evan Martin and contributors | Apache-2.0 | building |
| [NSIS](https://nsis.sourceforge.io/) | Nullsoft and contributors | zlib/libpng and others | making the setup program, which contains its installer code |
| [NumPy](https://github.com/numpy/numpy) | NumPy developers | BSD-3-Clause and others | picture and sound tools |
| [Pillow](https://github.com/python-pillow/Pillow) | Jeffrey A. Clark, Fredrik Lundh and contributors | MIT-CMU | picture tools, checking pictures |
| [Claude](https://claude.com/claude-code), an AI model | Anthropic | Anthropic terms | wrote much of the remaster's code, tests and documentation, directed and playtested by glhj2814 |
| [checkout](https://github.com/actions/checkout), [setup-python](https://github.com/actions/setup-python), [upload-artifact](https://github.com/actions/upload-artifact), [download-artifact](https://github.com/actions/download-artifact) | GitHub | MIT | automatic builds |

## Optional AI tools
The launcher downloads these from their own sources, and only if the player ticks them and agrees. They are not included here or in any release.

| Tool | Made by | Licence | Used for |
|---|---|---|---|
| [4x-SGI](https://openmodeldb.info/models/4x-SGI) | ChrisNonyminus | GPL-3.0 | units, buildings, pictures, text and films |
| [4x-FSDedither-Riven](https://openmodeldb.info/models/4x-FSDedither-Riven) | Jacob | GPL-3.0 | ground, and the smallest text |
| [UniverSR](https://github.com/woongzip1/UniverSR) | woongzip1 | code MIT, model CC BY 4.0 | high tones of voices and film speech |
| [PyTorch](https://github.com/pytorch/pytorch) | PyTorch contributors | BSD-3-Clause and others | running the models. The version for NVIDIA cards also holds CUDA libraries under NVIDIA's terms |
| [torchvision](https://github.com/pytorch/vision) | PyTorch contributors | BSD-3-Clause | loading the picture models |
| [spandrel](https://github.com/chaiNNer-org/spandrel) | chaiNNer contributors | MIT | loading the picture models |
| [safetensors](https://github.com/safetensors/safetensors) | Hugging Face | Apache-2.0 | loading the picture models |
| [einops](https://github.com/arogozhnikov/einops) | Alex Rogozhnikov | MIT | needed by the models |
| [NumPy](https://github.com/numpy/numpy) | NumPy developers | BSD-3-Clause and others | all of the tools; the sound without AI needs nothing else |
| [Pillow](https://github.com/python-pillow/Pillow) | Jeffrey A. Clark, Fredrik Lundh and contributors | MIT-CMU | reading and writing pictures |

PyTorch brings a few small helper libraries of its own. `tools/hdart/ai_tools.json` lists every file with its source and checksum. Both picture models were
found through [OpenModelDB](https://openmodeldb.info/).

## Ideas and formats
* The upscaled pixel art filter in `src/video_d3d11.c` was written for this project. It follows the idea of the xBR filters by Hyllian; no code was copied.
* whisper.cpp (Georgi Gerganov and contributors, MIT) with OpenAI's Whisper model (MIT) was used to understand the speech in the campaign videos. Neither they nor the transcripts are part of this project.
* Smacker video was made by RAD Game Tools. `src/smk.c` is an independent decoder that contains none of their code.
