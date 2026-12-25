do
  local function Quiet(known)
    return setmetatable(known, { __index = function()
      return Compat.Nothing
    end })
  end

  local function StandIn(name, known)
    if rawget(_G, name) == nil then
      rawset(_G, name, Quiet(known))
    end
  end

  local function StandIns()
    StandIn("T7Overcharged", {})
    StandIn("UIErrorHash", {})
    StandIn("DiscordRPC", {})
    StandIn("HotReload", {})
    StandIn("Console", {})
    StandIn("Axios", {})
    StandIn("MainLUA", {
      Revision = function()
        return rawget(_G, "DLLREVISION") or 0
      end,
      GetHardwareID = function()
        return ""
      end,
      GetHardwareCPU = function()
        return ""
      end,
    })
  end

  function Compat.Package(...)
    local ok, library = pcall(loadModule, "package", ...)
    if not ok or type(library) ~= "table" then
      library = rawget(_G, "package")
    end
    if not Compat.info.dll then
      return library
    end
    if type(library) ~= "table" then
      library = {}
    end
    pcall(rawset, library, "loadlib", function()
      return StandIns
    end)
    return library
  end
end
