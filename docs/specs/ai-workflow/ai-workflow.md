2026 12 19 1440 jorj 

goal  - no more agents conflicting 
no more 
agent A runs build
agent B waiting for build to finish bc build queue  whatever whatever wahtever
no more
agnet  C edited somethign while B was building so the entire proejct cnat build and we have to  spend 25 mintues building it again
no  more of 
friciton
no more  where humnan doesnt know what is going on  at any part of the rpocess
no more 
unkown why an agent takes  
a long tim to do something

no more  writing somethign or intending somethign to happen adnthen it doensthappen 

ok what is exampel flow

turn on pc
open dev loop dashboard
    i see
        build status
            latest version of game: g9292 
            status: working (building, pre flight, failed, etc)
                changes since last generation
                    finished issue-as924s...
                        now all npc behavior is thru lua for these sepcific modes:
                            tdm lua
                            ffa lua
                            capture the flag lua
                            payyload lua
                            surviev the disasters lua
                            juggernaut lua
                        proof
                            insert proof
                    finished issue-asr8924...
                        visuals are in lua too
                            old: 
                                revolver/config.json
                                    shot visuals in json
                            new
                                reusable library of .lua scripts
                                    revolver script
                                        shot visuals in the base v1 of it
                                            overridable per mode/.mproj
                        proof
                            there is no upper limit to proof, proof serves as a chance increaser that the requested behavior/implementation is working, there are no guarantees
                                we can get to lik e99.99999...%
                                but never 100%
                            human readable summary written by AI 
                                "u can see in path/to/events.jsonl from the run on 2027-02-27T01:23:45.892Z 
                                that the npc spec calls for 
                                "npc.movement.runsFromLua == true"
                                and 
                                "npc.movement.runsFromCpp == false"
                                and we have both these events
                                127x times for each one in the test
                                AND we passed these regression tests so we know that all previous good behavior works
                                AND we mutated the regression tests AND assertion tests (expected == actual) adn we got expected mutated results and failed regressions
        agent status
            agent A 
                name: lua-npc-fixer 
                agent model: deepseek flash v4.1 1017
                    or gpt 6 luna medium
                    or any other model
                goal: implement issue-a2499...
                current status: 5/6
                    issue-a2499: make it so all npc mvoement is done thru lua 
                        subissue-a4924: what in our specs/documentiaton is inaccurate   
                            subissue-b2489: find all specs relating to npc behaivor
                                DONE   
                            subissue-b0241: change them all to be accurate to whates intended
                                DONE
                        subissue-a3298: what is defined in code right now, like where are npc behavior decisions made right now 
                            DONE
                                not started, in progress, blocker: (reason), done
                                    every time something is done, it should have proof of it
                                        todo a general proof getter script?
                                        so an agent just calls it and it assembles a report etc of what it did and why what it did is working?
                        subissue-a9482: change all the code to be lua controlled, not c++ controlled
                            DONE
                        subissue-a8942: pass all tests and get all required events, all assertion tests pass, all regression tests pass, all mutations/randomization tests pass, meaning passed gate 1
                            gate 1:
                                gate 1 is like
                                everytihng AI can do it has done
                                    e.g. prove the game launches with ridiculous amounts of proof
                                at (iso 8601 time), ran command (cmd), it was detected live thru task manager + thru its own events.jsonl/debug logs at (iso 8601 time), 
                                events.jsonl events expected (psuedo):
                                    game.running == true
                                    game.notcrashed == true
                                    game.crashed == false
                                    game.doesntexist == false
                                assertion tests expected
                                    press button == it launches
                                        pass
                                    press X == it closes
                                        pass
                                regression tests
                                    the computer turns on == true
                                        pass
                                    ai exists and can do things == true
                                        pass
                                mutation tests
                                    change code so that pressing launch game == play a sound
                                        testing: does our cmd even work
                                        pass, expected: path/to/sound.mp3 playing == true, got expected
                                    change code so pressing X launches a new window
                                        pass
                                    change code BACK so pressing X closes the window
                                        pass
                                    on and on and on... 
                                    also randomization, what if im under resource pressure, what if a new AI model does it that isnt as strong, what if pc has been on for 999 days and kinda old or slow etc
                            DONE
                        subissue-a8222: get human review to pass gate 2
                            BLOCKER: human needs to review these specific things 
                                are npcs fun to fight
                                    TRUE
                                can u 
                                    1. ask ai to fix npc behavior
                                    2. watch code get changed live
                                    3. see npc behavior get changed live
                                    4. as well as AI sees events, logs, etc change live as well, and u both correlate this change to that change AI made
                                        TRUE
                                does the game behave in general as expected/wanted
                                    TRUE
                                are there any random regressions/things that stopped working for some reason
                                    FALSE: the weapon model for revolver doesnt show up
                                        todo: makes a new issue and then puts this as the issue to solve/figure out 
            agent B
                working on: issue-g4298
                    files likely to edit:
                        read from the issue tracker itself
        issues
            issue-a924292898 whatever: npc movement defined in lua
                status: 5/6
                owner: agent A npc-fixer-coder, as of (iso 8601 time)
                files likely edited: npcmovment.cpp, path/to/npctestproject.mproj/serverscriptservice/npcbehavior.lua 
            issue-as1332: revovler not showing
                status: 0/?
                owner: none as of (iso 8601)
                files likely edited: ?
        
agents A, B, C, D, and E are all working on different problems in the repo at the same time
current 2026 12 19 1503 behavior:
    stepping on each other
    waiitng for one anotehrrs builds
    device resoruce pressure slows buidls down
    confusion on who owns what, who can edit what, what is happenign where adn why etc

expected
    agnet A editing files A B C
    agent B editing files A B C 
    agent C editing files A B C D E
    ...
    this is fine 

if two agnets ediitng the same file, its fine
if two agents ediitng the same part of the same file, both must know what the goal is (what issue they are working on), and come to a conclusion on what the best solution for both issues to be  implemnted is
    e.g. agent A making npcs go from cpp to lua
    agnet B making npcs animations go from cpp to lua
    both editign a function psuedo that  converts cpp stuff to lua stuff 
    both issues have that file/function listed specifically a sa potential risk  bc multiple issues reference that
        BEFORE ANUONE EVEN STARTS DOING CODE FOR THE ISSUE
            MEANS the issue tracker thing can catch this stuff autmoaticallt before this even happens 
            so ideallt there is no convo needed  bc this doenst even happen 
    agents conversate and come to a conclusion of the function taht servers both their purpsoes and accomplishes both their issues

agnet C comes in 30 min after both agnet A and B are done and edits that function to be hwo it wants it to be 
    but the issue alreadyy was done that edits this function
    so waht to do?
    leave alone, change it, or what? 
    this i amnot sure wha tto do 

agents A B C are done and ready to build
agent D is still doing code and testing on previous generation's build using resource pressure
agent E is not done editing code
this means: do not build
why : bc not all agents are ready
    agent E not done editing code
    agent D is using device resources whcih makes build slower which makes everuone slower and take more IRL time 
    agent A B adn C can use this time to  get more evidence that their fix will work, e.g. running pthon tests of their code, a static compile checker, header fanout checker, can we get a better system of  building/header things so we dotn have fanout issue etc 

agent E is done editing code and ready to build
agent D still not done doing tests
why?
bc it was confused on who owned waht file, the pthon script tests for waheever its testing
solution: 
    1. no owner?
        idk
    2. no owner but trackall changes to see if smth breaks what was the last working version then go abck to that 
    3. issue tracks who owns what files
    4. issue tracks teh files liekly to be eidted
    5. issue tracks files likel to edit + what the likelt are gonnan be like
    6. issue does num 5  but its actual compiling working code like the issue tracker has the workign code and u just paste it into the file and then its fine 

agents all ready
now all changes go into 1 singular build
thats it

agent F joins and starts editing code while A B C D and E's changes are building
current problem: this invaidlates the entire build and then we spedn 49 more minutes  building the same things we alread build bc we  cahnged 1 header or 1 file or somethign happend smoehwere that broke it

solution: dont 
    u build = u are building ur own thing 
        u dont cre about the changes of  the code  
        u just care about the frozen version that u are building
        its fine for files to change bc its not the files that u are using to build it sjust  like idk
        requewsted changes?


problem 2026 12 19 1513 jorj
    quote from ses_d70d49146ffeTs3OiG5QX3E4A0 opencode
        I fixed the pre-worker build failure by regenerating the stale config/hot-reload/packet-ledger.json with devscripts/packet_registry_codegen.py; --check now passes.

        The approved replacement build (build-request-721631855f02) is queued through the root dev-loop, and I have a background observer watching it until terminal. After it publishes, I’ll run the pinned Set 36 TDM scenario and compare tick/burst timings against runs 20261219_192543 and 20261219_194217.

solution
auto do that
just automaticallt do that
antthing that is a fial lik ethis  auto do it

idk hwo to get it to be like whatver other failures or buidl friction things auto get done or auto fixed and not sure what the split is between me doing it  adn ai doign it 
