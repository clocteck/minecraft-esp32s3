local dir = assert(app.current().entry:match("^(.*/)[^/]+$"))
local game = require(dir.."modules/minecraft.so")
local savepath = dir.."journey2048.bin"
local test = false
local old, pulses, screen, written, native, closing = 0,0,0,0,false,false
local timer=tmr.create()
local closed=false
local volume,nextVolume=0,0
local padReady,stickReady,lookReady,blocked=false,false,false,0
local lang,nextLang,cpu,nextCpu=0,0,0,0
local function syncLocale()
  local lib=rawget(_G,"json") or rawget(_G,"sjson")
  local ok,raw=pcall(file.getcontents,"/sd/apps/settings.json")
  if not ok or not raw then return end
  local t
  if lib then
    local good,value=pcall(lib.decode,raw)
    if good and type(value)=="table" then t=value end
  end
  local id=t and (t.language or t.locale or t.lang) or raw:match('"language"%s*:%s*"([^"]+)"')
  if id then lang=tostring(id):lower():match("^en") and 1 or 0 end
end
syncLocale()
nextLang=millis()+3500
local function save()
  local data=game.save(0)
  if data and file.putcontents(savepath,data) then game.save(1) end
end
local function shutdown()
  if closed then return end
  closed=true
  timer:unregister()
  if native then pcall(key.off) pcall(app.set_home_exit,true) end
  if not test then pcall(save) end
  app.exit()
end
local function close()
  if not closing then
    closing=millis()+220
    if not test then save() game.save(2) end
  end
end
local direction,untilMs=0,0
local function onKey(code,ev)
  if code==key.HOME then
    if ev==key.LONG_START then close()
    elseif ev==key.SHORT then pulses=pulses|(screen==1 and 65536 or 16) end
  elseif code==key.UP or code==key.DOWN then
    local up=code==key.UP
    if screen==1 then
      if ev==key.START or ev==key.LONG_REPEAT or ev==key.LONG_START then
        direction=up and 4 or 8
        untilMs=millis()+450
      elseif ev==key.SHORT or ev==key.LONG_END then direction=0 end
    elseif ev==key.SHORT then pulses=pulses|(up and 1 or 2)
    elseif ev==key.LONG_START then pulses=pulses|(up and 4 or 8) end
  elseif ev==key.SHORT then
    if code==key.LEFT then pulses=pulses|(screen==1 and 8192 or 32)
    elseif code==key.RIGHT then pulses=pulses|(screen==1 and 64 or 16) end
  end
end
local function axis(v)
  v=v or 0
  if math.abs(v)<6000 then return 0 end
  return math.floor((math.abs(v)-6000)*1000/26768)*(v<0 and -1 or 1)
end
local function tick()
  if closed then return end
  if test then
    local s=game.metrics(0)
    if #s~=written and file.putcontents(dir.."test-report.log",s) then written=#s end
  else save() end
  if (app.exiting and app.exiting()) or not game.running() then shutdown() return end
  if closing then
    if millis()>=closing then shutdown() end
    return
  end
  local s=controller and controller.state and controller.state("ble-main")
  local live=type(s)=="table" and s.connected~=false
  if not live then
    s={}
    padReady,stickReady,lookReady,blocked=false,false,false,0
  end
  local raw=s.buttons or 0
  local b=raw&~(1024|2048|16384)
  if raw&2048~=0 then b=b|131072 end
  if raw&1024~=0 then b=b|16384 end
  if (s.lt or 0)>9500 then b=b|1024 end
  if (s.rt or 0)>9500 then b=b|2048 end
  local lx,ly,rx,ry=axis(s.lx),axis(s.ly),axis(s.rx),axis(s.ry)
  -- A key held when the controller connects must be released once before
  -- it can move the player or dismiss a tour. Board keys stay independent.
  if live and not padReady then blocked=b end
  blocked=blocked&b
  b=b&~blocked
  if b&(4096|32768)~=0 then close() return end
  if live and math.abs(lx)<300 and math.abs(ly)<300 then stickReady=true end
  if live and math.abs(rx)<300 and math.abs(ry)<300 then lookReady=true end
  if not stickReady then lx,ly=0,0 end
  if not lookReady then rx,ry=0,0 end
  if screen~=1 and screen~=7 and stickReady then
    b=b|(ly>500 and 1 or ly < -500 and 2 or 0)|(lx>500 and 8 or lx < -500 and 4 or 0)
  elseif millis()<untilMs then b=b|direction end
  local pressed=(b&~old)|pulses
  padReady=live
  old,pulses=b,0
  if millis()>=nextVolume then
    volume=sys.getvolume and sys.getvolume() or 0
    nextVolume=millis()+200
  end
  local now=millis()
  if now>=nextLang then syncLocale() nextLang=now+3500 end
  if now>=nextCpu then
    local ok,u=pcall(sys.usage)
    if ok and u and u.cpu_valid then cpu=65536+u.cpu0+256*u.cpu1 end
    nextCpu=now+500
  end
  screen=game.input(b,pressed,lx,ly,rx,ry,volume,lang,cpu)
end
local saved=not test and file.getcontents(savepath) or ""
local ok,err=game.start(saved,dir.."foley.pcm",lang,0)
saved=nil
if not ok then print("Minecraft",err) app.exit() return end
if key and key.on and key.HOME and app.set_home_exit then
  key.on(onKey)
  native=app.set_home_exit(false)==true
  if not native then key.off() end
end
timer:alarm(25,tmr.ALARM_AUTO,function()
  local success,why=pcall(tick)
  if not success then print("Minecraft",why) shutdown() end
end)
