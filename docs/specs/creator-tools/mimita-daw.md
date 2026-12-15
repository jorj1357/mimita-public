### 2026 12 15 1037 jorj flow example

open mimita
go to create
go to audio

ALSO FOCUCS HARD ON 240FPS 60HZ PERFROAMNCE FOR AUDIO EDITOR
if ua re in a editor of any kind u can prob get away with culling other things 
and if u ever are not at that good perforamnce level then need a ez method to flag whats goingon like a auto crash report
sneds where? idk C:\mimita-v9\docs\specs\debug-logging\ez-bug-report.md

create new project
u can skip all of these an djust press enter/OK and then it just fills in automatic defautls like bpm 120, empty teplate, etc
templaet: empty
  options: empty has nothing, hoodtrap, breakcore, house, ambient, snarecore, DnB, trap/rap/hip hop like smokedope2016, 

name: iso 8601 time + what u write
  2026-12-15T10:38:36.821Zi thought i knew him reimx.mproj
    are we doing mproj?
    idk
    cuz i want it to be a json but its cool for it to just be one file exnetiosn idk

press OK 

ok now im in basically it looks liek FL studio but 
1. live collaborationable
   i can see other ppls cursors who are connected
   and their chats thru the normal chat system
   later their voice too when we do voice chat
2. all in lua
  the window, the audio backend, the networking
  everthing is hot reloadable like thta like thats how 
  tats how strong the engine is  its netowkring able
3. scriptable + workable with AI 
  ai can do repeititve actions
  or give initial ideas
  or turn ur ideas into tracked ideas idk 

its basicallt literallt just fl studio 
f5 = playlist
  this thign with tracks
  u put patterns or samples in the playlist
  right mouse button hold on the timeline tracker thign at the top = 
  it turns red, ur selecting a whole section of the plalist 
  e.g. from 1 to 9 u select
  then, u can just render that 1 section 
  or u can do like ctrl + insert
  ti will insert that much space to the left of the selection
  so the original 1 to 9 becomes 9 to 17? 9 + 8 
  and then original 1 to 9 is now just total empy

left side of screen = samples
  press a button to add a folder of samples
  when u press it , opens file explorer liek pick a folder
    search for whatevre samples folder u have, pick that one
    boom now thats ur sample folder
  e.g.
  c:\users\me\music\samples\*
  it shows whatevr is in \samples\* 
  and u can scroll , i think shfit + scroll = faster
  midle mouse click = click and ddrag the whole thing so u cna scrollup down with that 
  and when u drag and let go quick, it inherits the velocity 
  fl stduio is super intuitive and fun to use like its pretty 
  so we should focus on that
  so drag and let go = it momentum inherits and slows naturally

f6 = channel rack
  when u have a new sample or plugin instrment thing it goes here
  we need initial plugins liek a synth liek sytrus , and we can use this to mkae whatevr sounds we need at the start
  white noise, drums, etc
  we also need a general midi library plugin 
  get a bunch bunch of free plugins and just put them into it and use those
  but u can drag a new sample from outside the window into the window into the playlist = it has a new unlinked entry in the channel rack
  e.g.
  i drag axxturel openhat.wav from downloads folder into the window, onto the playlist
  i see a 0.5 alpha previvew of what itd look liek if i dropepd it, updated like per frame but not super like idk , this focus here is instant feedback
  drop it in = it shows in playlist, and channel rack , no mixer path tho
  press ctrl + l to link it to the next available channel rack 
  ALDO

SHORTCUTS AND BINDS
  these ARE SO HUGE
  these ar e such a huge part of fl stduio
  these need to be visible instnatnly to whoever is playing
  or
  press this huge 
  no just we need a help or a wiki thing
  docs idk 
  C:\mimita-v9\docs\specs\accumulated-knowledge-wiki\accumulated-knowledge-wiki.md 
  C:\mimita-v9\docs\specs\help\help.md
  but
  ctrl + a = select all samples/things in playlist 
  ctrl + x = delete all selected
  ctrl + z = undo that last action or whatever other action u did
  ctrl + c = copy seleceted
  ctrl + v = paste selected
  ctrl + d = dupliacte selected? idk

` = console
to get into this,  run 
"audioeditor 1 | 0"
1 = open it
0 = dont be in it and b ein the game just game again
and connect ot networking so ur state to others is audio ediotr so they can see in their own dsashbaord of the server whos where and since when and working on what , if u choose to share 

f7 = piano rollllllllll
  this the most epic fun part
  left click = put a note
  theres a menu at the bottom interactive smoothly of velocity
  intiial veloc = hmmm idk? 0.8?
  1.0 = max veloc, hitting a note hard as u can loud as u can
  0.0 = muted veloc
  0.01 = barely audible
  but this is like converting to irl sounds like
  0.01 to 0.2 = soft piano key note
  0.2 to 0.4 = less soft
  0.4 to 0.6 = slightl below normal 
  0.6 to 0.8 = normal
  0.8 to 1.0 = loud max hitting volume 
  but u can do things like
  the max hitting liud volume sample just quieter 
  but pick ur sample or generator e.g.
  generral midi library 
  place some notes down
  change the bpm up down live like click + move mouse up = bpm up, move mouse down = goes down 
  placing a note = i hear it
  and the same timeline thing is in the piano roll too
  and if the pattenr is in the playlist, using piano roll thing to move the playlist playhead moves it in playlist as well
  if it snot, playlist does nothing
  ok i have a pattern with stuff in it 
  
go to plalist
select my pattern
  auto namaed "Pattern N"
  but u can f2 to rename it 
put in playlist
snappign: like 
per cell
cuz

1/4 snap = 4 spots in 1 beat
120 bpm = like house ish
so beat 1 beat 2 beat 3 beat 4 = 1 measure?
i tihnk?

1/8 snap = 8 spots u can place
1/16 snap = 16 spots
1/15 snap = 15 spots
all equally placed
u can pick like

1/1 snap to 1/64 snap
but the default is like auto
where
OMG SCROLLING 

playlist 
middle mouse button pushed in + move mouse up = zooms in, makes it wider, 
mouse down = zooms out makes tihnner
mouse left = playlist is grabbed so u are moving it left meaning u view the right of ir
mous right = vice cersa, move plalist right = u viewing the left of it 

i thknk?
could be like ctrl + mouse middle + mouse move up/down = zoom but not sure

ok i have a pattern cool
butwhat if i want to mkae samples and stuff and use samples
wellllllllll

we have the sample plugin like how fl studio has

drag any .wav, .flac, .ogg, .mp3, etc
all supported formats into the playlist or the window at all

current project samples: here
ur on device samples: here
  bc later we do like not just pc, 
  mobile and console and vr etc 
  and this current project can get other samepls from other people too 

it shows up in current project samples and then it also has liek a link to if its on ur computer
and who owns it/who put it into the project and when and info about the sample itslef
and a ID or a hash 
relates to  C:\mimita-v9\docs\specs\creator-tools\creative-everything.md
fundamental primitives/objets 

everthing gets a ID 

but 
drag a sample into the playlist = that sample itself is there

press top left of the sample thing = optiosn like
copy
paste
cut
delete
--- 
make unique
---
etc other options as time goes on

make uunique = importnat
that means it clones that sample which its the same sample but the project treats this a sa diffrent one
bc
if u have 100 of sample A v1 
and u time stretch it 
then all of that sample A v1 gets stretched to the new  time

if u makea new one and its unique, sample A v2
now
stretch all sample A v1 things
it doenst affect sample A v2

so u can individually stretch things

u can stretch time stretch with resmapling as default, stretch as mode 2 like
keep same pitch just slower or faster speed 
and formant bc stretch pro new frmo fls tdio  which is cool 
but resample is what u ognna use most the time 

f9 EFFEECTSSSSSS 
totally this is the hugest part
  f9 = effects rack?
  current on total left
  master on the right of current
  then
  insert 1... insert 16
  u can make more if u scroll to the right of the effeects rack 
  and press + 
  it mkaes a new one 
  scrollbar on the bottom of it and scrolling with scorll wheel goes up/down it 
  NEED SIDECHAIN
  sidechain = 
  insert 10 routes ONLY to insert 11
    it does not route to master it goes to insert 11
    which routes to master
    so, insert 11 muted = insrt 10 and all other things that route thru insert 11 = muted as a result
    bc insert 11 not sending any uadio info to master 
  AND AUTOMATION CLIPS
  right click and drag the playlist header thing for a little sectioon e.g.
  between beat 1 and 2
  1/4 of that 
  no
  prob the entire thing
  idk
  just not a lot
  select that
  then go to insert 12
  right click the volume knob
  click "Create automation clip"
    automation clip is a general capability
    its a keyframe thing 
    its awesome 
    it for any value u wanna keframe or edit live
    like
    volume, bpm, effect on/off, effect mixing in/not mixed in 
  put taht there
  put 3 poitns: 1st point at the start at hmm 0.8 volume? 
    1.0 = over, red
    0.8 = default 
    0.0 = muted entirely, like -255.3 dB or sometihgn in fl stduio 
  2nd point = like riiiight beofre the end of the clip
    press alt = u can move it not snapped to the timeline
    applies to antthing u want to move in teh plalist or antthing in the entire whaterever 
    2nd point = 0.0 volume
    so it linear goes from 0.8 default volume BTW
      right click a point in a automation clip
      write in its actual value like 
      default 0.8 ofr volume
      pitch can be like 0.5 or something
      then u can write exact value at exact time 
    3rd point like its time == automation clip end time
    and its value is 0.8
    this for hoodtrap the mute stop and start bc sounds cool
  automation clip its there in the timeline
  now, the insert that that clip is linked to will do that whenevr the timeline goes over itevery single time
  ok now we have volume muting things automation
  hmm
  we need efects

effects continued
  fruity parametric eq 2 is the biggest one
    visual EQ
    its awesome
  but
  some intial ones are
  reverb
  chorus
  delay!!!!!!! delay is huge 
  effector, bitcrush and other things
  vocoder/vocodex? i dont use it a lot tho and idk how to use it 
    its just linking inserts to other inserts and stuff 
  compressor
  limiter
    if sound is below N dB, mute? 
    if sound is above N dB, keep below N dB like compress dnamically
    if sound is below N dB, make it louder until its at the upper limit of N dB
    idk how it works totaly tho 
  SOFT CLIPPER
    on the master
    if its hoodtrap or something bass heavy if ur going for that sound style

  some custom/special ones are 
  OTT
  codec

samples continued
  resample means
    enalbe this little arrow at top left of the plalist 
    idk where but itll be somehwere
      define its position in lua!!!!!!!!!!!!
        frames, buttons, text buttons
        scaling for the screen space device agnostic
        input method agnostic etc
        ALL SHOULD AUOMATICALL BE Navigable by a controller 
        we need to get liek a kbm like fallback like
        whatver input device u are using u can use a kbm ingame contrller thing if the defautl sucks but idk 
    enabled = now stretching whatver sample u want = resmaple stretch
    so it gets longer in time and lower inpitch at teh same time the are not separate 
  resmaple is teh default
  ok i stretched epic kick.wav from like 
    seconds length? tikcs?
    audio project time? 
    it was N beats now its N beats? idk
    idk how to measure it numebrs 
    prob go with like
    cuz fl studio has a minimal sound length value like super duper small
    so just go how much of those long it is
    and the time of the original sample length 
  stretched from like hh:mm:ss
  00:00:01.5
  to
  00:00:05.0
  now its super low pitch and cool
  ok
  and put parametric eq 2 on the low end so it rumbels and makes bass clipping sound its good
  ok
  now
  righ clcik + scroll pick = pick new plalist tools
  normal = draw? click = place selected e.g. place selected smaple, seleced pattern
    u can pcik from
    samples, patterns, and auotmation clips in teh plalist that u want to place down 
  slice = other one
    click + hold = it shwos a blue line of where ur gona cut
    let go = if line intersecting a thing, using the minimal  time distance things, it cust along the closest fo those
    so u can get a diagonal cut if u want but its not gona be like actual diagonal
    its a lot of straight lines like 
    | 
        |
          |
           |
              |
               |
                |
                    |
    like that 
    shift + left clcik = its bound to the beats so ur not gonna just have free slicing of whatever
    right click + scroll up/down = pick whatever tool
    draw tool, slice, mute tool
    mute tool
      click something = mute it
      click muted thing = unmute it
      click + drag = all unmuted things get muted when u drag over them 
      all muted things UNLESS U ALR JUST MUTED THem get unmuted
      so u cant like  unmute things u just muted like idk 
      go by edge like if u let go or dont let go like
      idk
      so u dont need to be so ultra precise 
      make this configurable in lua the bindings and stuff so u can edit how it works live no restart no nothing 
  slice
    im using slice to chop up the last 75% of the epic kick i just stretchded from 00:00:01.5 to 00:00:05.0 time
    adn now its just the intiial thig
    now imputting one every beat or ever 1/4 beat idk
    and its like 133 bpm house song 
    so its liek 1 2 3 4 booom dance music
    liek caramel dansen
    and u cna play it live edit effects all live  it all happens live 
    and collaborationable
    like
    sending events to others like a transaciton not individual events 
    and others can pick hmmm
    my client's version
    client A, B, C, D's versions
    server canon version
    everyone sending requests to the serve to putthings into the song and stuff and then accepted ones are made canon 

do the same with hi hat, crash, snare, clap, any sound, 
effects
voice clips
  
need like voice recording and stuff, we might 
like if we get voic recording here we might as well do voice chat 

if we do midi/asio right then we can ge likt
voice chat = voice recording

press a big red recording button
enable/disable metronome
4..3..2..1..
click click click
then u start talking rapping  jus rhyming away
anda it shows ur  latest things f
pciked up from ur actual mic
into the plalist
then u can press like space or the circle button to stop recording
need to maek it ez to stop recording
also, mode can be like while ur recorindg no one can ehar u and u cant ehar anuone
prob relate to the console cmds like
vocie caht commands idk  C:\mimita-v9\docs\specs\ingame-chat\voice-chat.md 
need cmds for muting all muting specific  unmutiing all unmuting specific

boom u recorded ur sound
and u have a beat with like 808s samples u impored
effeects on the sounds u imported
f5 = plalist, f6 = channel rack, f7 = piano roll, f9 = effects rack

ctrl + s to save to ur client's device like on device storage in like idk
idk even the path bro
like

its 
idk
cuz we ahve like verrsioning and split realities 
so 
this psuedo but

c:/users/me/mimita/creations/audio/
mine/creations i made that are on m  device i am the init of these
remote/craetions i was particiapigntg in and i forekd or made a clone of and iw ant to edit mself 

ok it saves the .mproj there Heh bc we 
.mproj is jsut  json
.mpreg

ok now

ctrl + r = render

render window shows up
spam enter = u can just render with default settings to the default place
  BTW
  TIPS SYSTEM
  REUSE THIS OVE AND OVER AN OVER AND OVER ITS SO AWESOME
  BOTTOM RIGHT THE SCEREN SHOWS LIKE 
  WHERE it rendered to, when, what path, click me to open it, press L to unlock mouse and open the thing 
  opens the thing in the fodler its in  with it highlithed but not playing 

we also over time ned to add like
openutau
or
at least refernce this is how u can do things
AND I SHOUDL MAKE TUTORIALSSSSSS HOW TO MAKE EPIC FREAKING TUNES and stuff 

ok 
render options
path: default path shown
press button = open explorere
OR
RESUSE LAST EXPORT PATH
bc sometimes u jsut render to the same place over nadover
i render to dekstop 
so let ppl use last path, same predefined path, default mimita path, custom apth, 
and let them persist their path that they pick

render type
.wav , .mp3, .ogg, .flac, 
idk other ones

render quality
if .wav then high
if .mp3 then 
like 320kbps is  max? i think?
and like 4kbps is min?
idk
go for like 128kbps for yabujin old style 

adn then leave this expdnable later bc in actual fl studio thres like a bunch of random wahtever options

then the rendering u can watch it OR IT CAN AHPEPN IN ABCKGROUND 
tips 
the tip  of it rendering progrss
we need a default everything usees this progress tip funciton for wahetvre u are rendering
video
audio
a 2d aninm
3d anim
code compiling or updating
or someone updating something

which relates we need liek a central queue system
thats the createive dashbaorddddd
u casn see whos doing what where and rendering what and  whats happenign where etc 

but ok render it
it renders
240 FPS
60HZ
NO SLOWDOWN
RENDER 
GET ALL EVENTS FROM THE SERVER 
server does not store
if u want a file that is big then the host file owner 
or 
idk hwo toe ven do this but 
ifi ts like 100mb 
1gb
10gb
file
needed to render
idk bro
u might 
u can render with a placeholder
or u can get the owner to send u that file
idk
we prob could benefit from a server service
wich woudl maek sense monetixation wise
but
i think the best thing we could do is offer that
use themoney to make it so  we dont even need servers
bc
its gonna 

like literally put uourself out of business
tihs not a business this is a  tool for the world
a creation platform 
that does all of it
ideally

then u can use it to make games
play games
etc

but we have chisle, godot, unreal,e tc
i knowwwww i know
just bc we have blender doesnt mean u cant make a new one 


# MiMITA Music Editor and DAW

**Purpose:** specify an in-app multitrack audio editor for composing, arranging,
editing, and exporting music inside MiMITA.
**Audience:** audio, creator-tool, collaboration, and accessibility
contributors.
**Status:** DRAFT — target contract; implementation and performance proof
pending.
**Does not:** replace game music playback, claim parity with every commercial
DAW, or make sharing/collaboration a prerequisite for local creation.

## Vision

People can create a complete song inside the same MiMITA application they use
to play, edit video, and create worlds. A beat-grid-first workflow makes the
first loop quick to build; track lanes, piano-roll editing, automation, and
non-destructive clips support detailed work. The project is usable offline and
does not require an account or upload.

Live co-creation is a desired future capability: participants should be able
to work in one shared project rather than repeatedly sending whole files back
and forth. This depends on a reliable local project format, audio timing,
conflict handling, permissions, and network recovery.

## Product contract

- Import user-selected audio, show codec/metadata/errors, preserve the original,
  and create a project-owned reference or managed copy with an explicit relink
  path. The current music chooser extension inventory in
  `src/audio/music-manager.cpp` is a candidate input matrix: `mp3`, `wav`,
  `ogg`, `oga`, `opus`, `flac`, `aac`, `m4a`, `aif`, `aiff`, `caf`, `wma`,
  `mp2`, `ac3`, `eac3`, `mka`, `mp4`, and `ape`. Extension filtering is not
  proof the decoder accepts a file; probe and decode content, and identify an
  unsupported codec clearly.
- Provide a beat-grid arrangement, step sequencer, piano roll, named audio and
  instrument tracks, and a simple mixer. Arrange clips, notes, sample patterns,
  generated instruments, and automation with trim, split, move, loop, gain,
  mute/solo, undo/redo, and non-destructive save/reopen.
- Set tempo from 1 through 9999 BPM inclusive. Use integer/rational beat-time
  conversion so tempo changes do not accumulate floating-point drift. Support
  independently editable time signature, snap, loop range, and playhead.
- Provide sine and square generators, plus a small installed starter library
  of drums and instruments. Every bundled asset records source and license;
  missing or unsupported content is visible and never silently substituted.
- Edit imported audio speed and pitch independently, with preview and clear
  duration/quality feedback. Source media remains unchanged.
- Export a WAV master and the same arrangement as MP3 at 128 kbps CBR. Report
  actual format, rate, channels, duration, encoder, and validation result.
  MP3 encoding must use an approved, reproducibly available encoder whose
  licensing is documented before implementation.
- Keep import, waveform analysis, rendering, and encoding off the interactive
  game thread. While playback/editor work is active, measure against the
  integrated 240 FPS client and fixed 60 Hz simulation budgets.
- Luau may automate approved DAW editing actions through the transactional
  editor-automation API defined by the code-editor and Luau specs; it cannot
  access files or devices directly or bypass undo/validation.

Live co-creation and public music discovery are later capabilities. Do not
make local projects, imports, playback, or exports depend on an external
service.

## Evidence contract

### Good events

| Event | Emitted when | Required fields | Proof meaning |
|---|---|---|---|
| `audio_editor.project.opened` / `.saved` | A DAW project loads or its revision commits | `project_id`, `revision`, `content_hash`, `track_count`, `result` | The project is identified and persisted |
| `audio_editor.media.imported` | An imported asset is decoded and attached | `project_id`, `media_id`, `source_hash`, `codec`, `sample_rate`, `channels`, `duration_ms`, `result` | The selected source is usable and traceable |
| `audio_editor.transport.started` | Playback starts at the selected musical position | `project_id`, `bpm`, `time_signature`, `beat`, `sample_position` | Beat and audio clocks agree |
| `audio_editor.export.validated` | An export passes container inspection and full decode | `project_id`, `path`, `sha256`, `format`, `bitrate_kbps`, `sample_rate`, `channels`, `duration_ms`, `validation` | The output is a usable file with declared settings |
| `audio_editor.voice.preset.applied` | A generated actor voice preset is rendered or previewed | `preset_id`, `voice_revision`, `text_hash`, `duration_ms`, `result` | Voice generation is connected to the DAW without duplicating voice ownership |

### Bad events

| Event | Emitted when | Required fields | Proof meaning |
|---|---|---|---|
| `audio_editor.media.import.failed` | A selected file is unsupported, corrupt, or unreadable | `project_id`, `path_hash`, `reason`, `codec_if_known` | Failure is explicit and the project remains intact |
| `audio_editor.project.save.rejected` | Validation or storage prevents a save | `project_id`, `revision`, `reason` | The last valid revision remains recoverable |
| `audio_editor.tempo.rejected` | BPM is non-finite or outside 1..9999 | `project_id`, `requested_bpm`, `reason` | Invalid tempo cannot corrupt timing |
| `audio_editor.export.failed` / `.invalid` | Encoding or full-decode validation fails | `project_id`, `job_id`, `format`, `reason`, `partial_path` | No partial/corrupt file is reported as complete |
| `audio_editor.performance.budget_exceeded` | The stated editor workload violates an integrated game limit | `run_id`, `frame_samples`, `frames_over_4_167_ms`, `server_ticks`, `ticks_over_16_667_ms`, `hard_snapshot_timeouts`, `stalls_over_100_ms`, `max_frame_ms`, `max_tick_ms`, `largest_scopes` | A client frame exceeded 4.167 ms, fewer than 99.99% of server ticks met 16.667 ms, or a hard timeout/stall occurred |

### Accuracy indicators

- BPM accepts every integer from 1 to 9999 and rejects values outside that
  range; over a 10-minute generated click track, beat placement error is at
  most one output sample relative to the rational tempo clock.
- WAV and MP3 exports both decode completely; MP3 reports 128 kbps CBR and
  decoded duration differs from the arrangement by no more than encoder
  padding documented in the export report.
- Import and reopen preserve clip positions, tempo, pitch/speed settings,
  track order, and source identity; undo then redo restores the same hash of
  project state.
- Audio editor workload records every frame and tick in the declared run;
  every client frame is <=4.167 ms, at least 99.99% of authoritative server
  ticks are <=16.667 ms, and there are zero hard snapshot timeouts or server
  stalls above 100 ms under the integrated performance spec.

## Acceptance

1. Exercise every extension in the existing input inventory with a valid
   sample and a corrupt sample; decode the valid content, produce a specific
   useful error for the corrupt content, and preserve the original file.
   Place imported audio on a track, change speed and pitch independently,
   save, close/reopen the project, and hear the same edit.
2. Build a short musical arrangement using sine and square generators and
   installed licensed drum/instrument samples, set BPM to both endpoints (1
   and 9999), and verify the beat grid and transport against sample positions.
3. Export that arrangement to WAV and MP3 128 kbps CBR; fully decode each file,
   inspect metadata, reopen them in MiMITA, and listen to the resulting song.
4. Record subjective listenability review separately from format validation;
   a valid file alone does not prove that it sounds like a song.
5. Exercise missing media, unsupported input, corrupt input, save failure, and
   export failure. The previous valid project and source files remain intact.
6. Run the stated DAW workload in the same MiMITA executable. Every client
   frame must be <=4.167 ms, at least 99.99% of authoritative server ticks
   must be <=16.667 ms, and hard snapshot timeouts or stalls above 100 ms must
   be zero. Report the full frame-time distribution and server tick evidence.
7. Have a first-time creator produce an eight-bar drum/bass/melody loop with
   the step sequencer and piano roll. Record the task completion, missed or
   misapplied actions, audio underruns, and human judgment of editing clarity.

## Product principles

- Creation and local saving work without account rewards or pressure to publish.
- People can export their work in documented, portable formats where practical.
- Collaboration is opt-in and shows who can edit, listen, or export.
- Samples, presets, and voices expose their licenses and provenance.
- Resource use and latency are measured on low-capability devices.

## Decision log

### 2026-12-14 — Author weapon sound variants in the in-game audio editor

Decision: The in-game audio editor should support a creator workflow for
weapon sounds: clone an existing sound into a new editable asset, combine or
layer multiple sound assets into one result, trim the result, preview it, save
it as a distinct asset, and select that asset from the weapon's JSON
configuration. Keep the original sound unchanged. For the remote shotgun audio
request, the editor workflow complements per-weapon remote playback controls
and clip offsets; remote playback remains owned by the weapon/audio runtime.

Rationale: The user wants to control the remote shotgun sound and create
alternatives by copying the existing sound and combining it with other audio,
all from inside MiMITA. A clear before/after result is: before, remote NPC
gunfire repeatedly plays the same long shotgun clip; after, the weapon JSON
controls remote playback and its clip window, and the creator can make/select
shorter combined variants in the in-game audio editor.

Evidence/context: User request recorded in issue `issue-5497c63600c2` on
2026-12-14. Exact desired shotgun clip example: `start_seconds=0.01`,
`end_seconds=0.02`. This is an authoring requirement, not evidence that the
editor or remote playback supports it today.

Proof direction: In the editor, clone the source without modifying it, combine
two selected sounds, trim and preview the result, save/reopen it with the same
content hash, and select the resulting asset in shotgun JSON. In a pinned
two-client run, the remote actor plays that asset using the configured clip
window while local shooter audio remains correct. The issue owner must split
or sequence editor authoring and remote runtime integration if their existing
owners require separate implementation passes.

### 2026-12-04 — Apply the integrated Creator Studio performance target

Decision: DAW playback and editing must meet the named-workload 240-FPS
client and fixed 60-Hz simulation gates: 4.167-ms maximum frame time, at least
99.99% of server ticks at or below 16.667 ms, zero hard snapshot timeouts,
and zero stalls above 100 ms. This is not a guarantee across all hardware;
the target hardware and workload must be recorded.

Rationale: the Creator Studio goal requires audio editing and playback to keep
the game's performance targets while import, analysis, and export stay off the
interactive game thread.

Evidence/context: user context `ctx-5762bdd1075c`; tracker
`issue-5534074d9309`.

## Live collaborative editing and content-addressed samples — 2026-12-14

Each DAW participant keeps a local draft and can inspect the single
host-authoritative project revision. Clients submit typed note, automation,
track, clip, and mixer operations with stable operation IDs, resource/revision
IDs, and base revisions. The host validates permissions, bounds, compatible
timeline state, sample availability, and base revision before ordering and
broadcasting an accepted operation. Same-property conflicts preserve both
drafts and route through the shared live-revision resolution flow.

Samples are identified by content hash, independent of display name and local
path. A host may request an authorized upload or a client may request a
download; verified bytes are published to the project asset set and clients
fetch the referenced hash through the shared project transfer path. Show
progress, destination, and reason to the user. Verify declared hash, file type,
license/provenance, and size limits; hash equality proves byte identity only,
not that content is safe. A missing sample is explicit and never silently
substituted. Live collaboration and transfer use the world-project and live
revision owners; the DAW does not invent a second network protocol.

Good events: `audio_editor.operation.accepted/rejected` and
`audio_editor.sample.transfer.started/completed/rejected` include project,
revision, operation, author, sample hash, validation result, transfer direction,
and progress. Acceptance has two clients edit the same shared song, transfer a
sample once by hash, resolve a same-property conflict without losing either
draft, and reopen the persisted revision offline. Bad events include a client
applying an unaccepted note, a name/path being used as sample identity, a hash
mismatch, or an invalid sample replacing valid project content.

Decision log (2026-12-14, issue `issue-421c5be1669f`): specify DAW collaboration
as host-validated operations over independently editable local drafts, and
reuse the project content-addressed asset transfer for samples. Rationale:
collaborators need one visible shared result while keeping offline work,
asset provenance, and conflict recovery. Falsifier: one participant's edit
silently overwrites another's draft or equal sample hashes resolve to different
bytes.

## Related specifications

- [In-App Video Editor](video-editor.md)
- [Distribution](../distribution/distribution.md)
- [Music playback](../music/music.md)
- [Accessibility and portability](../../architecture/accessibility/accessibility.md)

