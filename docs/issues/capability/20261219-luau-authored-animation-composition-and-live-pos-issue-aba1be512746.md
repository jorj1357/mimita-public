# issue-aba1be512746: Luau-authored animation composition and live pose editing

## Human report (verbatim, immutable)

> we should move it from  c++ and json to being lua totally 
> 
> i wish we coudl mvoe whole project from  c++ to  lua or 
> idk
> just contniue to stretch lua sa much as we can  
> i want to make th animations defined thru lua and how they behave 
> 
> not thru  json or cpp
> cpp  defines like the functions  cpp liek teh tools and hammers 
> json  idk if we use that  thatmight eb fore liek settings and stuff  
> lua is for the combination of the actuall toosl that cpp exposes


## Agent suggestion

### 2026-12-19T19:28:47.044Z — animation-lua

Implement R-ANIM-LUA-01 in order: register validated presentation operations on the existing pose owner; add sandboxed evaluation and safe reload; migrate walk plus independent arm layer; prove runtime pose and reload; migrate remaining authored state policies incrementally.
