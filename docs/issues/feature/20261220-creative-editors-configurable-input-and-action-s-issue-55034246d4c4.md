# issue-55034246d4c4: Creative editors: configurable input and action sounds

## Human report (verbatim, immutable)

> we should put sounds for inputs too 
> 
> for the map editor and other creative editors 
> 
> mapeditor_interfacesounds* 
> 
> mapeditor_interfacesounds 0 | 1 =  0 means all off, 1 = all on 
> *_list = shows all actions that u can do e.g. copy paste cut  move rotate scale and the path/to/sound it has  for that action and its volume/pitch behavior , in numerical form 
> so like 
> 1... cut ... sound/path/to, pitchlow = N, pitchhihg = N, vollow = N, volhigh = N 
> 2... paste... sound/path/to etc etc
> 
> *_setvol (action ID) (0 to 999, 0 = mute, 1 = full volume, 999 = 99900% volume) = saves to a .json for ur devices settings
> *_setpitch (action ID) (0 to 999, 0 = 0% pitch , 999 = 99900% pitch
> 
> rotate someting 1 degree about an axis = play this sound
> 
> move something 1 meter about an axis = this sound
> scale something 
> 
> hover over a button = this sound, we have right now
> click a button = this sound, 
> 
> ctrl + z = this sound, hold ctrl + z = this sound plays over and over each time ur holding it bc it auto repeats bc ur holdingn it 
> 
> ctrl + x = this sound 
> 
> ctrl + c = this sound
> ctrl + v = this sound, both should sound simialr to each other 
> 
> scroll wheel to make camera faster/slower = this sound, faster speed = same volume higher pitch, slower speed = saame volume lower pitch 
> 
> ctrl + s anywhere = this sound, scale volume + pitch by bytes saved. so 
> 
> min/max vol = 0.5 to 1.5, meaning 50% of 100% default volume, and 150% of default 
> min/max pitch = 0.1 to 1.5, meaning 10% of the 100% default ptich, and 150% of the default ptich 
> 
> saving like a small text file like 100kb = min volume like 0.5, max pitch like 1.5,  saving a bigger thing like a whole map editor project like 10mb = volume like 0.9, pitch like 1.1 , saving a huge thing like 100mb = volume like 
> 1.3 and pitch like 0.6
> 
> saving 1gb or more = 1.5 vol max, and 0.1 pitch lowest itll go according to the json values 
> 
> todo need to maek the sounds but can u make this an issue and suggest other actions 
> to get instant reactivity and feedback so its fun


## Deferred

### 2026-12-20T16:17:02.945Z — editor-interface-sounds

Reason: Duplicate intake from retried command; canonical issue issue-d7fa0cda413f.
Until: (not set)
