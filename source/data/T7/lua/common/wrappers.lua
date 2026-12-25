local function wrapper_chain()
  local chain = rawget(_G, "CoDxOpenerChain")
  if type(chain) ~= "table" then
    chain = setmetatable({}, { __mode = "k" })
    rawset(_G, "CoDxOpenerChain", chain)
  end
  return chain
end

local function wrapper_present(current, tag)
  local chain = wrapper_chain()
  local step = current
  while type(step) == "function" and chain[step] ~= nil do
    if chain[step].tag == tag then
      return true
    end
    step = chain[step].inner
  end
  return false
end

local function wrapper_mark(wrapper, tag, inner)
  wrapper_chain()[wrapper] = { tag = tag, inner = inner }
end
