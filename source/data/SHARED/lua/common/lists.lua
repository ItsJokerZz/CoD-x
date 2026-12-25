local codx_wrap_lists

do
	local function wrap( element )
		local list_type = LUI.UIVerticalList
		if element == nil or type( list_type ) ~= "table" or type( list_type.UpdateNavigation ) ~= "function" then
			return
		end
		if element.updateNavigation == list_type.UpdateNavigation then
			element.noWrap = false
			element.blockRepeatWrap = false
			element:updateNavigation()
		end
		local child = element:getFirstChild()
		while child do
			wrap( child )
			child = child:getNextSibling()
		end
	end

	codx_wrap_lists = codx_guard( "list wrapping", wrap )
end
