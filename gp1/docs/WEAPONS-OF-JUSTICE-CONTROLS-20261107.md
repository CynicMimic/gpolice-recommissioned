# Weapons of Justice PAL controller investigation, 7 November 2026

The source is the supplied European PlayStation disc, volume `GPOLICE_WOJ`, serial `SCES-01625`. The following table describes the Havoc/Venom gunship. Vehicle-specific exceptions and differences between the three controller configurations are retained below. Recommissioned’s current PC behavior, bindings and rollback are described in the [native controller guide](NATIVE-CONTROLLER.md).

## Gunship layout

| Physical input | PAL Digital / Analog 1 | Xbox 360 position |
| --- | --- | --- |
| D-pad on Digital, left analog stick on Analog 1 | Horizontal turns, forward lowers the nose, pulling back raises it | D-pad or left stick |
| Cross | Forward thrust | A |
| Triangle | Reverse thrust | Y |
| Square | Fire primary cannon | X |
| Circle | Fire secondary weapon | B |
| L1 | Hover upward | LB |
| R1 | Cycle secondary weapon | RB |
| L2 / R2 | Strafe left / right | LT / RT |
| L2 and R2 together | Hover upward | LT and RT together |
| Select / Start | Change view / pause | Back / Start |

The eight changeable actions exclude pitch, turn, Select and Start. The default Havoc layout has no dedicated scan, airbrake or downward-thrust button. In the controller configuration screen, Cross selects, Triangle goes back and Square restores defaults. These menu meanings differ from the same buttons in flight. The recovered training text at `RES.RDT+0x2283968` and `+0x2283a68` independently describes movement, strafing, hover, the primary cannon and locked secondary missiles. The squad training message at `+0x23923b0` also treats cycling the secondary selection and issuing its action as distinct inputs.

Analog 2 assigns one stick to pitch and turn and the other to strafe and fore/aft thrust. Its visible weapon buttons are R2 for primary, L2 for secondary, R1 to cycle and L1 to hover. The PAL screen shows stick diagrams in the first six rows. The reset table still contains face-button values in the four hidden movement slots. An implementation copying those integers without checking the menu and vehicle code would miss the sticks. On this profile the gunship bypasses the two-trigger hover chord. The game can swap sticks and invert pitch independently. Inverting pitch affects the D-pad as well. The original settings code at `FRONT.BIN+0x186f4..0x18720` wrote Up/Down IDs 4/6 with inversion off and 6/4 with it on in the instruction probe.

For other craft the same button can cause a different action. The on-screen help identifies Raptor jump/glide and Rhino brake in the upward-movement row, with Corsair leaving that row unused. Corsair rolls on the strafe inputs and has no reverse flight. Rhino brake also appears as contextual help for strafe. Those vehicle meanings come from the sequel. The PC port’s Havoc/Venom profile uses the gunship column.

## Disc identity and REA

The single 701,479,296-byte MODE2/2352 track has SHA-256 `d8ab752890a3f186a97f42758632c072606b6f63703c2c5a4e9ac70938d9b20d`. Its cue selects track 1 at sector zero. The read-only sector reader checked the ISO9660 descriptor and both endian copies of each extent. For extracted data sectors it checked sync, mode, the duplicated XA subheader and Form 1 before taking the 2,048-byte payload. The boot configuration selects `SCES_016.25`.

The installed REA 6.4.0 artifact provider recorded a seven-node graph covering a deterministic local ZIP and its six unchanged disc members. Each member digest and length was independently compared with the sector reader’s result. The inspection ID is `ev_d018677a27d016525f870a1c8e929f0536ff2981d0deb37a29853a923baf77be`. Its nested member inventory is `ev_ccc0c2b45ea326a0928f1ca0f0ad96a73893cd6642a732b6746bee3a8a915984`. The [machine-readable record (reference)](HISTORICAL-REFERENCES.md#ref-7b21df7567c6) contains the serial, hashes, ISO sector addresses, probe outputs and native-code locations.

The disc uses the PlayStation R3000 instruction set and a PS-X executable plus raw overlays. REA’s Ghidra provider rejected that ISA even when given a correctly identified MIPS-I ELF envelope. The provider admits a narrower MIPS32 Release 2 profile. The instruction results below came from direct Ghidra 12.1.4 and Capstone inspection of the original bytes, plus running the relevant original instructions in Unicorn 2.1.4. Direct Ghidra recovered the reset, row-index, remap, axis-calibration, held-input and edge-input functions. Their representative C listings and the original REA envelopes are retained privately under `local/woj-pal-rea/`. The ELF envelope places one unchanged payload at its original address. It is an analysis aid, distinct from an executable on the disc.

## How the game builds an input frame

1. The first-port boot routine at `0x8002b540` reads connection status, controller type, the active-low 16-bit button word and, when present, four analog bytes. The bit walk starts at mask 1 and shifts once per physical button. The input state tracks held and new-press flags separately. The query at `0x8002be68` reads held state, while `0x8002bd50` consumes the new-press flag. This distinction matters for menus, held fire and one-shot commands.
2. The selector at `0x80018f28..0x80018fdc` chooses a 14-word game profile. Type 4 uses the digital table at `0x8003fbec`. Type 7 uses `0x8003fc24` or `0x8003fc5c` according to the alternate-profile flag at `0x80040169`. The shipped initial flag is zero. The game has separate copies for factory reset and player settings.
3. The controller screen reads ten English labels beginning at `FRONT.BIN+0x444`. Eight correspond to editable rows. `0x8006dfe8` translates their visual order into action slots using `7, 6, 0, 2, 3, 1, 5, 4`. The drawing routine follows that result into the selected binding array before drawing a button glyph. `0x8006e3c4` copies eight factory button IDs for the selected configuration. Digital and Analog 1 produce IDs `8, 9, 14, 12, 15, 13, 11, 10` in displayed action order. The remap routine at `0x8006e04c` searches for the newly pressed button and swaps assignments. The frontend iterates only eight assignable button IDs.
4. `MAING.BIN+0x4eaf0..0x4ed98` converts the selected profile to a game action word. With the normal default table and the test’s initial latch, Cross emitted `0x100`, Triangle `0x20`, Square `0x8000`, Circle `0x10`, L1 `0x40`, R1 `0x280`, L2 `0x4` and R2 `0x8`. Select emitted `0x2000` and Start `0x800`. Right shoulder’s two bits demonstrate why a single raw button cannot simply be treated as a PC scancode. Some secondary actions switch between edge and held queries using a game-owned latch.
5. The rotorcraft overlay handles combinations after decoding. `GAMEGYRO.BIN+0x6c28..0x6d68` distinguishes individual strafe inputs from both together. In Digital and Analog 1, the combined branch adds `0x40` and sets the same hover flag used by L1. Synthetic MIPS runs covered neither trigger, left only, right only and both in each of the three profiles. Only the two standard-profile combinations synthesized hover. The fore/aft code at `+0x6a44` and `+0x6b30` also compares the time since the previous release to `0x12c` and selects different thrust states. Matching button positions alone does not reproduce the sequel’s boost physics.

## Analog response and spare inputs

The controller returns right X, right Y, left X, left Y in the four analog packet bytes. The boot routine at `0x8001accc` selects which stick owns steering, optionally complements the pitch byte, then maps each channel through stored center and endpoint calibration. For a test packet of `11, 43, 176, 218` with full-travel calibration, default yaw/pitch became `176, 218`. Invert alone produced `176, 37`. Stick swap produced `11, 43` and swapping plus inversion produced `11, 212`. The gunship compares calibrated first-stick pitch and yaw to a central band, with values below 107 and above 147 on the opposite steering paths. The response includes nonlinear arithmetic at larger deflection. Calibration, the original flight timestep and this response curve affect feel.

The alternate profile gates extra right-stick thrust and strafe in `GAMEGYRO.BIN+0x6974..0x6d18`. With the default ownership, right Y forward supplies forward thrust and right X positive supplies rightward strafe. Analog 1 keeps its ordinary forward/back and strafe buttons. A PC adaptation may choose sensitivity and deadzone in its own coordinate system. An equal numeric deadzone alone does not establish equal flight dynamics.

The raw decoder recognizes L3 and R3 as physical bit positions 1 and 2. Each was injected in isolation. Both produced zero mapped flight action bits. The normal gunship tables, button setup allowlist and direct constant-ID query scan in the gunship and frontend overlays contained neither stick click as a gunship command. A different vehicle overlay, `GAME.BIN`, directly queries those IDs at offsets `0x48e4`, `0x4908`, `0x4960` and `0x4984` under an alternate analog-mode condition. This makes stick clicks suitable for PC-specific gunship commands while preserving the distinction between this finding and other vehicles.

## Validation and coverage

The instruction probe executed the three reset cases, eight row indices, 16 isolated button packets through the decoder and game-mask builder, four stick-swap/invert combinations, two digital inversion cases and all 12 trigger-chord combinations. The reader verified six member hashes against the REA graph. The private console emulator independently reached the original controller screen. Captures under `local/woj-pal-runtime/` show all three columns, the row-specific help and the menu footer. These checks support the physical layout and its context. They leave force-feedback patterns, every mission-specific equipment gesture and subjective handling parity open.

For a local recheck, run `.venv/bin/python local/woj-pal-rea/execute.py` from the native checkout. It uses the privately retained input members and prints the measured tables, action masks and axis values. The public-facing history here contains hashes, observations and addresses. The privately retained disc material stays outside Git.
