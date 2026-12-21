# issue-e31e8b81f02b: Universal MiMITA Device Lab and supported nested virtualization

## Human report (verbatim, immutable)

> can u amke an isue about this  liek
> 
> the isuse end goal is
> inside of mimita, creator things, u have a virtual machine and can do whatever other OS u want 
> 
> any OS can virtual machine any other OS
> 
> windows > linux
> linux > mac
> android > windows
> android > ps4
> ios > VR
> VR > linux 
> etc
> 
> and they can chain together as well
> 
> linux > windows > linux > mac > android > ios...
> any OS can virtual machine any other OS
> 
> and its an actual virtiaul machine with memory and stuff
> and so we can use ti to test like 
> idk concerns about storage and making mimita too big 
> i wnt to keep it as smalla s possible 
> 
> but like u can test features thru any device any OS
> so that its like one universal program/app, mimita
> 
> bc relates to teh bigger vision of 
> i think mimita if it can become like tap water or a hammer or nails or roads or just public infrastructure  so boring so useful so constatnly used and reliable that its boring , works on whatever device u use, etc
> like literallt until its boring making it better and more reliable until its like plumbing for the world creatiev and game thigns  
> at elast one solution for creating things and plauing games 
> 
> but how do we start tihs? what can we do right now? do i get azure signing right nwo?


## Agent suggestion

### 2026-12-20T15:58:18.208Z — universal-device-lab

Proposal: keep the MiMITA client small. Use an authenticated runner registry and on-demand image cache. Prefer remote native runners when local virtualization is unavailable. Show local VM, emulation, remote device and blocked as distinct modes. Nest only when hardware and guest support it, with CPU/RAM/disk quotas. First prove Windows host to Linux guest using one pinned scenario and journal, then Linux host to Windows where licensed. Arbitrary nesting is unproven. Azure Artifact Signing signs Windows artifacts only and is independent of VM testing. Microsoft documents initial SmartScreen warnings and nested virtualization limits. Sources: https://learn.microsoft.com/windows/apps/package-and-deploy/code-signing-options and https://learn.microsoft.com/en-us/azure/virtual-machines/windows/nested-virtualization . Apple and console targets need their authorized toolchains and hardware; a simulated screen is not device proof.
