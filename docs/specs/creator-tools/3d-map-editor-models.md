2026 12 18 1837 jorj

map editor  spec

1. go into mimita
2. go to create or my creations 
3. go to 3d
4. press make new one or  pick existing one 

now I'm in 3d world editor in the last spot I left off 

on my right 
parent: .mproj 
inside this has 2d 3d  audio video anythingn else we want 

inside project name.mproj
3d
under 3d
it's folders and whatever like

myawesomeproject.mproj
    2d (folder)
        not sure what to put here other than like 
        krita has .kra, save it like that = save layers etc
        save it as .png = no layerrs just a image
    audio (folder)
        fl studio has .flp  
        so here we idk? have that too 
        a version that lets u open it and then 
            BTW NEED CORSS PLATFORM THINGS
                export from mimita to 
                    ableton
                    fl studio
                    reaper
                    cubase
                    antthing else
        prob just like samples/folder of sounds used
        and patterns and their data
        just stored in json like
        projectBPM: 120
        patterns
            piano1
                note(sha256 ID or differnetiable ID so no two are the same)
                    timeStart:
                        0.912381 OR 
                        beat 9? idk? the measures etc needs work ehre
                    timeEnd:
                        1.12429
                        or 
                        beat 10 ? idk 
                    note:
                        C#
                            like Eb, F#, Bb, G#, etc 
                            or jsut G, B, F, C, D
                            antthing
    video (folder)
        davinci has i have no idea what the have 
            we need to make it so its super code able and inspectable 
            and json 
            just store in plain ez to read json data
            over time we get more efficient
            bc plain ez to read = usually inefficient for computers
            but i want to be able to even know whats going on where
        same thing as music thing? idk
            files
                path/to/overlay.mp4
                path/to/epicsound.mp3
            timeline
                timeline 1 (has all the things for that timeline like all text, all effect layers, all subtitles, all mp4s mp3s gifs etc)
                    objects
                        effectLayer1
                            videoTrack: 1
                            audioTrack: 1
                            videoAudioLinked: true/false
                                default = true
                                moving it frmo track 1 to 2 = audio and video both to track 2
                                video tracks = 1,2,3,4,5, but going up, start at 1 and hten up = higher
                                audio tracks = N-1, N-2, N-3... = start at 1, go down and get higher numebrs 
                                both linked
                            effect: invert color
                                timeStart: 0.1148439
                                    OR frame 149
                                    OR (if its 60hz replayy and 60hz ticks) tick 149
                                timeEnd: 0.12942
                                    OR frame 151
                                    OR tick 151 
                        text
                            properties
                                text:
                                    "hi this is
                                    the text and 

                                    demonstartes line breaks"
                                textColor:
                                    colorMode:
                                        allText
                                            all text in it
                                        wordsText
                                            specific words
                                        lettersText
                                            specific letters?
                                posiiton:
                                    cmaera is viewing text in an actual 3d world
                                    so 
                                    text pos 0,0,5 = its 5 meters above the camera of the project like if its at 0,0,0 for this video project only
                                    u can also make multiple cameras and switch between active cameras or have multiple active cmaeras so u can ahve multiple povs on whats happening in the video/3d etc 
    code (folder)
        serverscriptservice (object)
            objects always have properties
            everything has properties, folders are objects, i think everythung is an object/entity with properties u can inspect
            properteis of servescriptservice are
                serverHz:
                    finallyy we have variable server Hz
                        default: 60
                            we dont rl have variable server hz
                            2026 12 18 1950 i know specs are magic and dont know time but  i dont tink we ahve like one 
                            like
                            we should be able to put like
                            in a .json 
                            or this
                            not even .json anymore
                            in a .mproj => serverscriptservice.serverHz.Value
                            be able to change it to 61, 249, 295839583, 1, 48949, 59, 64, 128, etc 
                            or even negative, but not sure how to do that? how thatd work? projectiles un explode, move right now = moved already in the past? idk
                    HzToRealityTime
                        might not need? 
                        1 hz = 1/60 IRL second
                            resulting in 60hz
                        u could do like
                        1 hz = 333 IRL seconds
                        which means like    
                            idk
                            but 1 server tick every 333 IRL seconds
                            suuuuuuper slow
                            maybe big desync but idk 
                    uncapped true/false
                        default: false
                        if uncapped, runs as fast as it can
                            warning unstable etc etc
                    HzMinimum
                        idk like 59.99
                    HzMaximum
                        idk like 60.01
                        if default
                hasRoomCode/isDiscoverable
                    true/false
                    true = has room code, its listed on server list, other ppl can find it at any time
                    false = itts on ur compuer only , no room code, no one else can join it except u 
                priority
                    like windows task priority?
                    idk might not need
            each project has this? every single time? or no? idk?
            bc things are runing on a server
            if server running = these scripts are running
            but thatd mean future projects/things u create have to be client/server?
            but thats cool bc then u can mkae whatever ur doing live collaborationable and not just inherently solo
            this where all the scripts go like
            actorStuff
                healingPoolScript
            securityStuff
                giveRewards
                doDamage
                teleportEntity
                messageToAllClientsConnected
            etc
    3d (folder)
        world (folder)
            grasslands (folder)
                spawnarea (folder)
                    healingpool (model)
                        water (part)
                            2026 12 18 1906 jorj idk how to do this but DONT put it as a script direclt under this for healing
                            itd be like
                            if actor touching then
                                server.tick()
                                    actor.hp += actor.maxHP/100
                            so if uhave 100 hp, ur at 33 hp its like 35... 37... 39...
                            if u ahve 999201 hp, and ur at 210942 hp, its like, 210942... 281442... 326093...
                                so u dont have to wait forever to heal fully 
                            BUT DONT Put this as a child of this part, bc then u cant reuse the logic
                            rather, put it as a child of serverscriptservice ? idk?
                            and work based on the tags?
                            e.g. this part is tagged isHealingPool: true
                            serverscriptservice script runs and 
                            if actor touching part and part:getTag("isHealingPool") == true then
                                server.tick
                                    actor hp += actor max hp
                                end
                            do it like that probably 
                        wall1
                        wall2
                        wall3
                        wall4
                        fountainInTheMiddle
                    shops
                        shop1
                        shop2
                    monsterspawns
                        spawn1
                            monstersToSpawn
                                pick from the templates?
                                    no this should be like a .lua file that u go in there and edit 
                                    bc it gona have diffrent behavior like 
                                    always keep N alive
                                    spawn only when an actor inside the volume
                                    spawn onl when a specific actor's ID inside the volume
                                human/reality actor
                                    public key
                                    private key
                                        password A
                                        account with sha256/ID 1, e.g. 1357 is the ID
                                            if actor with ID 1357 then
                                                spawn 999 monsters
                                            else
                                                spawn 1 monster
                                        password B
                                        id 2
                                        password C
                                        id 3...
                                so prob do it thru lua
                        spawn2
            rocklands
            moonworld
            marsworld
            thesunworld
            hellworld
        actors (folder)
            npcs are here bc serverscriptserveice just reads the children of this folder
            and then
            clones them and puts them in the world to do stuff
            e.g.
            walk into mosnter spawn zone, server script = cloens goblintemplate, names it idk, goblin, it has its own special unique ID so no two model goblins are the same, no two parts should be the smae, no two objects should be the same i think, all ahve diffrent sha256 IDs i tihnk?
            clones it
            puts it in an area in the monsterspawn zone
                or, dont even do that, put a random part and then spawn it at that parts pos + a offset like 0,0,10 = alwas 10 meters up above that part 
            goblintemplate
                actorObject
                    animations
                        THIS IS HUGE this is aboslutelyy huge we need animations
                        to do animations, we reuse all existing things
                            gizmos
                                1 = select
                                2 = move
                                    ONL the move handles arrows show up
                                3 = scale
                                    ONLY the scale handles show up
                                4 = rotate
                                    ONLY the rotation gizmo circles show up
                                        ez toggle to switch from relative to that part/relative to world up/down
                            timeline
                                need a reusable, .lua defined timeline function that other projects use
                                timeline in 3d animaiton maker = timeline in video editor = timeline in audio editor = timeline in 2d animation maker 
                                and defined on ticks, bc things in here move thru time using ticks
                                    todo later: when we dont have ticks, event based? 
                                    idk
                                    or when we dont have client/server architecutre we ahve smth different 
                            intended flow
                                select a part or object of the actor, e.g. plrOrigin point, leftArm, Head
                                move it using the gizmos, move, rotate, scale?
                                    might not need to scale animatio
                                    but do support it regardless
                                    for a part getting bigger in an animation
                                idle anim creation
                                    at tick 1, leftArm pos relative to plrOrigin = pos
                                    at tick 15, 
                    actorPreset
                        THESE ALL NEED TO BE DEFINED in lua like no .json 
                            clone the preset from .lua into this project if u pick whaeteevr one this is
                            and hten that project overrides it 
                            OR
                            even better
                            make it up urself
                            expose general capabilities
                            or do it in a special way like
                                if actor is here within distance then 
                                new object attachemtn 1 , parent = monster torso
                                new obj attachemnt 2 , parent = target actor
                                new object rope , parent = monster torso 
                                server.tick()
                                    rope length -= rope length
                                        if rope length less than 1 
                                            rope length = 1 
                                            break/dont do this function antmore dont spend work on it 
                        presets: 
                            fun CS terrorist
                            fun CS counterterrorist
                            stabber monster
                            griever monster
                            chainsawboss monster
                            easy TDM
                            normal TDM
                            hard TDM
                            super hard TDM
                            elite TDM 
                                personality:
                                    defaults:
                                        redGuy
                                            emotions
                                                happy
                                                    0 = not ahppy at all, 1 = happiest ever
                                                    these constatnly update as a result of world events like
                                                    friendly actor close + talking to them = happiness goes up, fear/nervousness goes down
                                                sad
                                                    0 = not sad at all, 1 = saddest ever ever
                                                confidence? or is this emergent?
                                                    from like happiness + fear + ability idk
                                                anger
                                                disgust
                                                jealousy
                                                greed?
                                                fear
                                                nervousness?
                                            phrases
                                                THESE SHOW IN THE CHAT Andu can turn them off/on in ur ingame console so u can turn them all on off, 
                                                    reuse the mute functions for players!!!!!!
                                                    treat npcs like players just use those same paths
                                                    and they show up in the leaderbaord same as players do too
                                                happy
                                                    "FEELING FREAKIN AWESOME RIGHT NOW GUYS",
                                                    "CANT WAIT TO PUNCH (recently seen actor, human or npc) IN THE FACE",
                                                    "WOW... I LOVE FOOTBALL"
                                                sad
                                                    "DUDE STOP IM SAD NOW",
                                                angry
                                                    "YOUR REALLY P#@*$&&NG ME OFF BUD",
                                                fearful
                                                    "RED GUY IS OUTTA HERE! PRONTO",
                                                jealous?
                                            tendencies?
                                                revenge
                                                    0 = dont rememebr who killed me at all, 1 = i onl will kill who kileld me/an ally and onl focus them
                                                memory
                                                    0 = 0% chance to rememebr u, 1 = 100% chance to rememebr u 
                                                        like things about u?
                                                        what weapon u used,
                                                        ur plastyle
                                                        ur name?
                                                        idk
                                        pro
                                            emotions
                                                same
                                            phrases
                                                happy
                                                    "Pleasant",
                                                    "Nice time",
                                                    "Good"
                                                sad
                                                    "Bad",
                                                    "It's all wrong",
                                                    "Useless pro",
                                                angry
                                                    "Stop",
                                                    "Duel",
                                                    "Kill",
                                                fear
                                                    "What",
                                                    "Do not",
                                                    "Escape"
                                        chudly
                                        abusiveboy
                                        jason
                                        defaultGuy
                                            happy
                                                " "
                                            sad
                                                " "
                                            anger
                                                " "
                                            fear
                                                " "
                                                    bc default guy doesnt talk doesnt think doent do anthting
                                                    at least we odnt think
                                                    deafualt guy = the terrorist in csgo character 
                                                    like doesnt do antthing but what u contrl him to do 
                                        lomando
                                            happy
                                                matbe random japanese text
                                                matbe random unicdoe characters
                                                idk
                                                some characters need to be like totall just not normal at all
                                            sad
                                            anger
                                            fear
                                        volcanicChan
                                            happy
                                                super hyper over the top ADHD ultra stimulation all the time
                                            sad
                                            anger
                                            fear
                                weaponset: (number)
                                    revolver, shotgun, rocket launcher, chainsaw, mace, swordsword
                                        pick from mimita weaposn that are default in the game OR weapons taht u make
                                            path/to/customweapons? where path? 
                                            how to make it so others can downlaod ur weapons from plauing ur game/doing ur creation? 
                                aimErrorDeg: 0.2 degrees
                                fireCadenceInterval:
                                    1 = 1x firing rate, 0.2 = 0.2x firing rate, 10x = 10x firing rate
                                    if u hover over a thing like this it should show u waht taht even means and the c++ code that direct defines it so u can change it if u want/this .mproj's refernecs to this
                                goal:
                                    killNearestActor
                                    protectNearestActor
                                    beCloseToNearestActor
                                    objective
                                        bomb?
                                            defuse/attack
                                            plant/defend
                                        payload
                                            get close to it
                                movementMode:
                                    walking
                                    crawling
                                    rolling
                                    flying
                            ultra elite TDM
                            dummy/does nothing
                head (part)
                    position
                        worldPos: 
                            1240.2, 1494.2, 94.21
                        relativePos:
                            relativeTo:
                                pick a part/object in the world
                                e.g. plrOriginPoint
                                or
                                another part
                                but imagine plrOriginPoint is like 1300, 1200, 900
                                ur relative pos, if ur +3, +1, -1 is
                                3, 1, -1
                                relative to that point/selection u made 
                                if it has a position it can be relative to that posiiton 
                                and we dont needt o stick to just 3 dimensiosn we can do 2d 3d 4d etc 
                    color
                        0,123,0
                            if u put somethign like 0,999,0 its just gonna be like extra extra extra green
                            support like -1e39, 1e8249, 6, ridiculous values 
                    size
                        1.1, 0.5, 1.5
                            support like 0.00000...1 to 1e999999
                            like no upper limit on a parts size or lower limit
                    materialpreset
                        wood
                        metal
                        plastic
                        plaster
                        fabric
                        corrodedmetal
                        flesh
                            useMaterialTexture
                                true/false?
                                    value here = true, bc head = flesh
                                use the material visuals or a texture from the assets folder
                                todo need better explanaiton, its just, do u want flesh to be flesh material or wood, or a new texture, or a thign u made urself texture, etc
                            faceTop
                            faceBottom
                            faceLeft
                            faceRight
                            faceFront
                                materialUV
                                    x = 1
                                        1 = default, 10 = stretched 10x across X axis
                                    y = 1 
                                        1 = default , 10 = stretched, 0.1 =  0.1x stretched across Y
                                texture
                                    todo need smth like
                                    if ur part has N faces its not just front/back its like
                                    click the part's actual face = highlight it with a border around it 
                                        click i think with alt + left click?
                                        or, blender mode, press tab = go into vertices/edges/faces mode?
                                    border should be like glowing,
                                    client side rendered, 60 tick client side loop not frames, tick 1 = orange, tick 30 = black, tick 60 = orange again, loop indefinitely until u deselect it 
                                    list all textures in /assets OR
                                        if u have other user's assets/textures etc, list those as well
                                        sort by:
                                            alphabetical
                                            date modified
                                            creator
                                                alphabetical
                                                date downloaded/recieved
                                                    most recent
                                                    most old
                            faceBack
                            density
                                idk like 0.8kg^3
                            bounciness
                                0 = none, 1 = 100% energy bounce preserved, 2 = 200%, 99 = 9900% preserved bounce
                                value here = like 0.01
                            splinteramount
                                0 = none, 1 = any hit splinters, wood would be like 0.8 
                                value here = like 0.0
                            dentamount
                                0 = none, 1 = any hit dents it, metal is dentable
                                value here like 0.1? some denting, but a dent more likely a puncture
                            punctureamount
                                0 = none, 1 = any touch is a hole thru it, like punching a hole thru paper = puncture. 0 = this object cannot be punctured by antthing at all. 0.0000...1 = with a sufficiently high energy/force it can be punctured
                                    like 1e23 or ridiculous amounts
                                value here = 0.25?
                            heatAmount
                                0 = doesnt get hot at all never interacts with heat, 1 = instant transfer of the heat of surrounding obejcts?
                                so flesh might be like 0.01 bc not burn easily
                            burnThreshold
                                0 = it witll never burn, it burning == false, 1 = it burning == true, alwas burning
                                so same ehre? like 0.001 matbe idk 
                                    all should be tweakable live 
                            todo more, bc this i dont think is all
                                intention here is 
                                    a part that is metal, 10x10x10 meters, part shape cube, unanchored, cancollide = true
                                        metal + 10x10x10 meters = super huge, heavy, dense cube
                                        this should interact with the world in an emergent way,
                                        drop it on a wooden house = a huge sound, a lot of debris, the sound shouldhave bass like 250hz and below shaking rumbling, a lot of debris should show for the hit, in a cone shooting out from the point of impact toward the part that is hitting the other part
                                        like
                                          /^\
                                         / | \
                                        /  |  \
                                           |
                                           |
                                           |
                                           |
                                        a big explosion outward from where u hit it 
                                        more force of the hit = more debris, louder/lower sound, more visuals,
                                        with enough force, it will glow, heat should be a thing
                                        and gravitational lensing/shockwaves, if somethign is fast enough, it should make a soundwave
                                    a child of that part = a rope constraint
                                        constraints:
                                            rope
                                            rod
                                            spring
                                            hinge
                                            motor
                                            todo add more
                                    another child of that part = attachment(number)
                                        e.g. attachment1, attachment2, attachment3...
                                            toggle on/off being able to see teh attachemnts/select them in the world not just in the object explorer on the right 
                                            with a console command, exposed thru the map editor gui
                                            maybe like
                                            mapeditor_attachmentsvis 0 | 1?
                                            idk
                                        select the attachment = u can move it using the gizmos, move, scale(? its a infinitely small point), rotate
                                    a child of a new part, default: plastic material + material texture, 1x1x1 meter part, 123,123,123 color, 0,0,0 rotation etc, anchored = true
                                        anchored = it will not move at all, whatsoever
                                        it is infinitely stuck to its position 
                                        attachment2
                                            alalalal
                                        rope constraint
                                            length: 10 meters?
                                                cannot get longer than this 
                                            visible thickness: 
                                                0.1 meters ? 
                                            startpoint
                                                attachment1 of the big metal part
                                            endpoint
                                                attachment2 of this current part
                                    now, since this part is anchored, and the other part is super duper heavy, 
                                        we can move the huge heavy part around by clicking + dragging the smaller anchored part around using the move gizmo
                                    the bigger heavy part will swing around natrually bc of the momentum that the constraint has 
                                    u can use this to swing it into a house, the house made of wood/plaster/drywall/brick/etc, strong, but not as strong as the metal block
                                        it will crash thru the house and break a hole in it
                                    throw the big metal block at an actor = it does huge knockback + dmg + actual material damage to the parts that they are made of
                                        force = speed + angle of hit 
                                            1k m/s, dead on, corner hit = huge force
                                            10 m/s, grazing shallow angle, face hit = small small force 
                                        and do this like real life not like idk, fake or exaggerated too much, 
                                        get real values so that we have to get the actual values
                                        if we find that to do what is intended we need a part that has 100k kg^3 density then we will do that
                                        keep it like real life so u ahve real life toys u can mess with in this game 
                leftArm
                rightArm
                torso
                leftLeg
                rightLeg
                actorobject
                animation
                    walk
                    idle
                    attack1
                    gethurt
                tag(?)
                    isMonster: true
                    isHostile: true
                ID/sha256 ID/whatever
                    a8742sdhfb27msdfu74...
                        so u can refer to this specific goblin OR all the other goblins that are from this goblin OR idk 
            demontemplate
            chargertemplate
            humanActors (folder)
                admin
                    me!!!! at lest m  account in mimita
                        same things as a npc has , parts, properties, etc
                    actorObject
                        bc im an actor
                        preset
                            custom
                                bc im human and whatever 
                    dateCreated
                        june 17 2026 i think
                        age
                            idk like 200 days as of 2026 12 18 
                    inventory
                        all the tools/items i have in m inventory
                        sword
                        revolver (model)
                            grip (part)
                                shape = block, color = 80,80,80, material = metal
                                    this is aphsical object
                                    it can do damage if u hit someone with it or throw it 
                                    drop an item by pressing backspace
                                    pick up an item = it is stored in ur persistent from now until time is done inventory
                                    u will ahve that item/tool/object for until the  real life unievrse explodes
                                    unless u drop it with backspace
                                    then u wont have it
                                    todo figure out 
                                    bc persistent inventor liek that shoudlb e liek currencies and stuff
                                    per gamemode/project inventories idk prob different 
                                    idk 
                                TO GET PARTS TO STICK TOGETHER, USE A WELD
                                TO PUT ALL PARTS TO STICK TOGETHER BUT NOT BE ANCHORED 
                                select all parts with ctrl + click 
                                click a button in the GUI
                                    its a command exposed thru gui
                                    e.g.
                                    mapeditor_constraintadd weld
                                    it will add weld constraint object to the active selected object, 
                                    and then the properties of that weld object, the parts that are welded to it = their names in the game are how u see as the client, internal is sha256 IDs, e.g. a824... welded to b812... and a824 has like 0.01, -0.25, 0.16 offset relative to b812, and a diffrent world pos
                                        if thats even how we should do it 
                                and now this whole model all parts are welded together and the parent weld is in the grip?
                                    could be in the model itself
                                    a child of the model = a weld
                                    the weld has primary part and secondary parts?
                                    prim part = grip
                                    secondar parts = all the other parts u selected
                                    but then how u get other itesm to be welded without just  clicking them all individual? idk
                            barrel (part)
                            ironSights (model)
                                closer (part)
                                further (part)
                            

                        rocket launcher
                        grenade launcher
                        shotgun
                        etc
        weapons (folder)
            magicalRevolver
                weapons.json values go here!!!!!! this is how we make new weapons
                type: projectile bullet
                    hitscan
                        idk what to put here 
                        hitscan boring
                    projectile
                        melee
                        explosive
                        bullet
                mode 1: do this but i dont liek it its kinda boring
                    damageMin
                    damageMax
                    damageFallOffStartMeters
                    damageFallOffStartMetersDamageMult
                    damageFallOffEndMeters
                    damageFallOffEndMetersDamageMult
                mode 2: do this
                    projectile.partType 
                        part
                            normal properties
                        meshPart
                            normal properties + what mesh do u wanna use
                                path/to/mesh.glb or other formats
                                OR
                                later, 
                                its exact sha256 ID so u get that version of the model to use for it
                                todo cloud retrieval? but how to not have centralized server? idk
                    projectile.material
                        steel
                            200 kg^3 densit
                            super hard
                            doenst break doesnt get hot
                    projectile.shape
                        a part can ahve multiple shapes
                        shapes:
                            cube
                            wedge
                            sphere
                            cone
                            truss
                    projectile.size
                        default 1x1x1
                        but here, prob 0.01x0.01x0.02
                    projectile.muzzleVelocity
                        default like 1,000 m/s?
                        can be like 999,999,999 m/s
                        or like 0.01m/s
                    projectile.gravityInfluence
                        -2149 = goes up at -214900% grav influence
                        -1 = goes up at -100% gravity influence
                        0 = weightless
                        1 = full gravity influence
                        2 = 200% grav influence
                        99 = 9900% grav influence
                    need to be abel to recreate antthing with thees properties
                    projectile.Explosive
                        true/false: here , false
                            means on touch = explode or no
                                on touch event = is object/entity A intersecting/going to intersect object/entity B either this tick or the next tick 
                                    bc tunneling, continuous detection
                            if true, then touched = true
                            if false, then skip dont spend work on it 
                    i dont think this is all but we prob can have more

                    

also under  .mproj might be 
server script service 
when you start the project running in 3d running in mimita this server script service runs automatically it goes 
this is where server scripts do stuff 

right click anything in the object explorer 
it has a bunch of options 

.mproj > serverscriptservice > add object > add script 

double click the script 
opens the script inside of a code editor within mimita 
a generalized function  for code editor Todo need figure out if we have that 
but 
one singular text editor probably like terminal 
works like vscode 
scan the workspace whatever folder you open mimita in 

mproj, serverscriptservice, script name default is 
"Script"
 every object has properties 

a part = part color 255,255,255, material, texture 
material or texture UV scaling x/y
texture = the pngs with the game
material = transparent pngs that might even be ingame generated 
wood texture, metal texture, metal, carpet fabric, plaster, plastic, drywall, anything 

materials also 
part material presets 

wood = density like 
absolutely no idea density of these materials but 
use actual IRL metric numbers 

wood = like 10kg^3
metal = like 500kg^3
glass = like 1kg^3
fabric = like 0.5kg^3

a material you pick from the material presets it works per the part size

2026 11 17 0919 jorj 

3d modeling like blender
and aboslute yes
ensure that 

like
u can export/import
from any other thing any time all the tiem 

mimita shouldb e liek a hammer
i dont own the 
hammer suscription
udont need subscription to use the hammer
u dont  need to  give taxes money to me  to use hammer
none of dat
NONE OF Dat.

2026 10 13 1908 jorj todo explain

cuz if u put 3d modeling inside of the .exe
alreadt
and its fun
and it works
and its  ez to export and import other models from elsehwere
and u can like show ur models to a distribtued  idk market or 
sharing what u made in a  more accessible way thanj ust Hi guys heres the model 
i think its  cool