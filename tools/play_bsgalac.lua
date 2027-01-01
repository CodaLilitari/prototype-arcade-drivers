-- Plays Battlestar Galactica for a test. Start it with -autoboot_script tools/play_bsgalac.lua -autoboot_delay 0
-- Settings are environment variables: MISSION=195,66 (yoke position of the box: 85,66 3,000 miles, 140,66 6,000,
-- 195,66 9,000, 140,30 PRO), START=200 (first frame with a coin, 0 for the attract mode), FUEL=0 (original) or 1 (doesn't run out),
-- LOG=1 (prints scenes), OUT=folder with A, B and ST (first and last frame, step) or SHOTS=1,2,3 for pictures,
-- BTN=button,first frame,last frame
local f=0; local mc=manager.machine; local m=mc.devices[":maincpu"].spaces["program"]; local F={}; for _,p in pairs(mc.ioport.ports) do for k,fl in pairs(p.fields) do F[(k:gsub("%s"," "))]=fl end end
local B,C,X,Y=F["P1 Button 1"],F["Coin 1"],F["AD Stick X"],F["AD Stick Y"]; local out=os.getenv("OUT"); local scr=mc.screens[":screen"]
local mx,my=(os.getenv("MISSION") or "140,30"):match("(%d+),(%d+)"); mx,my=tonumber(mx),tonumber(my)
local fuel=os.getenv("FUEL")
if fuel=="0" or fuel=="1" then F["Fuel"].user_value=tonumber(fuel) end
local a,b,st=tonumber(os.getenv("A") or "0"),tonumber(os.getenv("B") or "0"),tonumber(os.getenv("ST") or "60"); local last=""; local start=tonumber(os.getenv("START") or "200")
local shots={}; for w in (os.getenv("SHOTS") or ""):gmatch("%d+") do shots[tonumber(w)]=true end
sub=emu.add_machine_frame_notifier(function() f=f+1; local g=f-start
 if start>0 then
  for i=0,3 do if g==30*i then C:set_value(1) elseif g==6+30*i then C:clear_value() end end
  if g==500 then B:set_value(1) elseif g==506 then B:clear_value() end
 end
 local s=m:read_u8(0x6f); local q=m:read_u8(0xcb)
 if (s==14 or picked) and not done then picked=(picked or 0)+1; if picked==5 then X:set_value(mx); Y:set_value(my) elseif picked==50 then B:set_value(1) elseif picked==56 then B:clear_value() elseif picked==70 then X:clear_value(); Y:clear_value(); done=true end end
 local bt=os.getenv('BTN'); if bt then local n,p,q=bt:match('(%d),(%d+),(%d+)'); local fb=F['P1 Button '..n]; if f==tonumber(p) then fb:set_value(1) elseif f==tonumber(q) then fb:clear_value() end end
 if s==8 then if q==42 or q==43 or q==46 or q==47 or q==89 or q==90 or q==93 or q==94 then Y:set_value(220) elseif q==59 or q==12 or q==97 or q==95 then Y:set_value(240) else Y:clear_value() end end
 local t=string.format("scene=%d state=%d wave=%d",q,s,m:read_u8(0x256)); if t~=last then if os.getenv("LOG") then print("SEQ "..f.." "..t.." fuel="..m:read_u8(0xed).." mission="..m:read_u8(0x76)) end last=t end
 if out and ((f>=a and f<=b and (f-a)%st==0) or shots[f]) then scr:snapshot(string.format("%s/f%05d.png",out,f)) end
end)
