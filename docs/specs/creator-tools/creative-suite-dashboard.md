2026 12 14 1706

this is the 1 place to view 
if u are in a server/in mimita
bc u run teh serve on ur pc
u can see frmothe servre like

creativedashboard 1 | 0
1 = show it
0 = dont show it go back to game

You are: admin
View your projects 
    code
        sick phsics experiment.lua
            Not replicated. Click to replicate to other clients
    3d
        zombie.glb
            Not replicated. Click to replicate to other clients
    2d
        mimita thumbnail.png
            Not replicated. Click to replicate to other clients
        super creepy face.mproj (mimita project file? for video, audio, 2d, 3d, etc)
            Not replicated. Click to replicate to other clients
    video
        epic killcam.mproj
            Replicated generation 1212 fully at event #138942224422, 2026-12-14T17:17:49.839Z, server tick 818792, to clients sha256id1, id2, id3
                (so uc an see what user ids have that version of ur project)
    audio
        world lampshade snarecore.mproj
            Not replicated. Click to replicate to other clients

need smth that shows like what kind of mproj it is like 3d, 2d, code, audio, video, etc 

Last updated: iso 8601 time, N ticks ago, client's local timezoen time 

Clients connected:
supercooldude123
admin (you)
Jeff_the_smoker
bunsbunsbuns
Nooooooooo

In audio editor:
Nooooooooo

In map editor:
Jeff_the_smoker

in video editor:
supercooldude123

in code editor:
bunsbunsbuns

in dashboard:
admin (you)

History of edits
iso 8601 time, server tick N, user verb thing

Event #192294204, 2026-12-14T17:09:06.714Z, server tick 198585, admin added piano roll note #82489333, note C#, length 1/16 using sample "goyard snare.mp3"

Event #1399484943, iso time, servre tick 994282, Jeff_the_smoker changed audio project "My cool ass beat" BPM from 192 to 212

Event #138944438, iso time, server tick 2284918, supercooldude123 requested export of video project "Sick ass freakin clip i got" at iso time, server tick 2284918, with 1024x768 resolution, @60 fps, 5,000 kb/s bitrate. This export is on generation 1782 of video project "Sick ass freakin clip i got", server canon generation: 1785

all going to liek a queue system so the server is not overloaded
so u can view the queue as well like what event we are on,
 how behind we are how much events we are behind on, 
 server hz/perfromance 
 
 bc we sitll need to ahve the server working for npcs
  and ppl running around and doing edits and stuff 
  so we need a work queue to not overload it 

networking

general
1. event
events is what each thign u request to do is seen as 
each event get its own unique +1 from the prev event ID 
so event 1, 2, 3,... 842948, 842949, 842950
for as long as servr running
what about when a serve running for 100,000 uears? run out of numbers
thats ok, when u hit a upper limit e.g. like 2147b whatever
do event a1 (a = ascension, u hit the limit before, prob put info like for lore when u hit the limit),  a2, a3... 

or do decimals? just keep adding decimals
idk bro
or prob do sha256 ids not numberrs
idk 

2. cursor pos
60hz send i tihnk mod 1?
bc its cute
i want to see where everone is and what theyre doing and so we cna colalborate on things an di can throw things at their cursor and their cursor gets hit or interacted with 
or clicking on someone elses cursor does things for them too idk 

3. state
client A is in game mode (no editor things active)
clinet B is in 3d ediotr
clinet C is in audio editor 
client D, E, F is in  code deitor
clinet G is in 2d editor

send ur state like idk 
reliable? or 
same as sending pos 
but send as an event not polling? idk

4. object?

a object = a audio editor note, a 3d editor cube/block/keyframe in a clip/name of a object, a line of code, a code file, a npc, a npc's arm, a npc's arm's 7th vertice 

5. save/load/redo/undo/history/fork/conflict

client requests save of their own project 

--- 

3d editor (map editor)

2d editor

code editor

audio editor

video editor