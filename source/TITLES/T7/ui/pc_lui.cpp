#include "TITLES/T7/includes.hpp"
#include "SHARED/memory/arena.hpp"

#define T7_LUI_FILES(X) \
    X(0, "ui/uieditor/menus/lobby/common/lobbyserverbrowseronline.lua", "ui/uieditor/menus/lobby/common/lobbyserverbrowseronline.lua") \
    X(1, "ui/uieditor/widgets/horizontalscrollingtextbox_14pt.lua", "ui/uieditor/widgets/horizontalscrollingtextbox_14pt.lua") \
    X(2, "ui/uieditor/widgets/pc/serverbrowser/serverbrowserbutton.lua", "ui/uieditor/widgets/pc/serverbrowser/serverbrowserbutton.lua") \
    X(3, "ui/uieditor/widgets/pc/serverbrowser/serverbrowserdetails.lua", "ui/uieditor/widgets/pc/serverbrowser/serverbrowserdetails.lua") \
    X(4, "ui/uieditor/widgets/pc/serverbrowser/serverbrowserflag.lua", "ui/uieditor/widgets/pc/serverbrowser/serverbrowserflag.lua") \
    X(5, "ui/uieditor/widgets/pc/serverbrowser/serverbrowserheader.lua", "ui/uieditor/widgets/pc/serverbrowser/serverbrowserheader.lua") \
    X(6, "ui/uieditor/widgets/pc/serverbrowser/serverbrowserheadericoncolumn.lua", "ui/uieditor/widgets/pc/serverbrowser/serverbrowserheadericoncolumn.lua") \
    X(7, "ui/uieditor/widgets/pc/serverbrowser/serverbrowserheadernamedcolumn.lua", "ui/uieditor/widgets/pc/serverbrowser/serverbrowserheadernamedcolumn.lua") \
    X(8, "ui/uieditor/widgets/pc/serverbrowser/serverbrowserplayerrow.lua", "ui/uieditor/widgets/pc/serverbrowser/serverbrowserplayerrow.lua") \
    X(9, "ui/uieditor/widgets/pc/serverbrowser/serverbrowserrow.lua", "ui/uieditor/widgets/pc/serverbrowser/serverbrowserrow.lua") \
    X(10, "ui/uieditor/widgets/pc/serverbrowser/serverbrowserrowinternal.lua", "ui/uieditor/widgets/pc/serverbrowser/serverbrowserrowinternal.lua") \
    X(11, "ui/t7/utility/pcutility.lua", "ui/t7/utility/pcutility.lua") \
    X(12, "ui/t7/utility/starterpackutility.lua", "ui/t7/utility/starterpackutility.lua") \
    X(13, "ui/uieditor/widgets/pc/utility/inputtextfield.lua", "ui/uieditor/widgets/pc/utility/inputtextfield.lua") \
    X(14, "ui/uieditor/widgets/pc/utility/textinputwidget.lua", "ui/uieditor/widgets/pc/utility/textinputwidget.lua") \
    X(15, "ui/uieditor/widgets/pc/utility/starterpackwatermark.lua", "ui/uieditor/widgets/pc/utility/starterpackwatermark.lua") \
    X(16, "ui/uieditor/widgets/pc/craft/craftemblemeditmouseinstructions.lua", "ui/uieditor/widgets/pc/craft/craftemblemeditmouseinstructions.lua") \
    X(17, "ui/uieditor/widgets/pc/utility/keyboardinputoverlay.lua", "ui/uieditor/menus/pc/keyboardinputoverlay.lua") \
    X(18, "mods/menumodsload.lua", "ui/uieditor/menus/mods/menumodsload.lua") \
    X(19, "mods/widgetmodsload.lua", "ui/uieditor/widgets/mods/widgetmodsload.lua") \
    X(20, "mods/entrymodsload.lua", "ui/uieditor/widgets/mods/entrymodsload.lua") \
    X(21, "ui/uieditor/widgets/hud/console/console.lua", "ui/uieditor/widgets/hud/console/console.lua") \
    X(22, "ui/uieditor/widgets/hud/console/consoleentrycontainer.lua", "ui/uieditor/widgets/hud/console/consoleentrycontainer.lua") \
    X(23, "ui/uieditor/widgets/hud/console/consoleentry.lua", "ui/uieditor/widgets/hud/console/consoleentry.lua") \
    X(24, "ui/uieditor/widgets/hud/console/consoletext.lua", "ui/uieditor/widgets/hud/console/consoletext.lua") \
    X(25, "ui/uieditor/widgets/hud/console/consoleicon.lua", "ui/uieditor/widgets/hud/console/consoleicon.lua") \
    X(26, "pc/lobbysteam.lua", "lua/lobby/lobbysteam.lua") \
    X(27, "pc/keyboardtextfield.lua", "ui/t6/menus/keyboardtextfield.lua") \
    X(28, "pc/modsutility.lua", "ui/t7/utility/modsutility.lua") \
    X(29, "pc/core_patch_pc_require.lua", "ui/uieditor/menus/core_patch_pc_require.lua") \
    X(30, "pc/serverbrowserfilters.lua", "ui/uieditor/menus/pc/serverbrowserfilters.lua") \
    X(31, "pc/serversettings.lua", "ui/uieditor/menus/pc/serversettings.lua") \
    X(32, "pc/tauntbindswidget.lua", "ui/uieditor/widgets/charactercustomization/tauntbindswidget.lua") \
    X(33, "pc/tauntwidget.lua", "ui/uieditor/widgets/charactercustomization/tauntwidget.lua") \
    X(34, "pc/splitscreenlobbybuttonpc.lua", "ui/uieditor/widgets/lobby/common/splitscreenlobbybuttonpc.lua") \
    X(35, "pc/lobbymembermp45.lua", "ui/uieditor/widgets/lobby/lists/lobbymembermp45.lua") \
    X(36, "pc/lobbymembermp45.lua", "ui/uieditor/widgets/lobby/lists/members/lobbymembermp45.lua") \
    X(37, "pc/choosecharacter_cardclickbutton.lua", "ui/uieditor/widgets/pc/choosecharacter/choosecharacter_cardclickbutton.lua") \
    X(38, "pc/craftsideselectorbutton.lua", "ui/uieditor/widgets/pc/craft/craftsideselectorbutton.lua") \
    X(39, "pc/serverbrowsercheckbox.lua", "ui/uieditor/widgets/pc/serverbrowser/serverbrowsercheckbox.lua")

#define T7_LUI_REPLACEMENTS(X) \
    X(0, "ui/uieditor/widgets/footerbuttonprompt.lua", "ui/uieditor/widgets/footerbuttonprompt.lua") \
    X(1, "ui/uieditor/widgets/keyprompt.lua", "ui/uieditor/widgets/keyprompt.lua") \
    X(2, "ui/uieditor/menus/craft/emblemeditor/emblemeditor.lua", "ui/uieditor/menus/craft/emblemeditor/emblemeditor.lua") \
    X(3, "ui/uieditor/menus/craft/emblemeditor/emblemeditormaterialpicker.lua", "ui/uieditor/menus/craft/emblemeditor/emblemeditormaterialpicker.lua") \
    X(4, "ui/uieditor/widgets/pc/craft/craftactionbutton.lua", "ui/uieditor/widgets/pc/craft/craftactionbutton.lua") \
    X(5, "ui/uieditor/widgets/pc/craft/craftactionslider.lua", "ui/uieditor/widgets/pc/craft/craftactionslider.lua") \
    X(6, "ui/uieditor/widgets/footerbuttondoubleprompts.lua", "ui/uieditor/widgets/footer/footerbuttondoubleprompts.lua") \
    X(7, "cac/attachmentcosmeticvariantselect.lua", "ui/uieditor/menus/cac/attachmentcosmeticvariantselect.lua") \
    X(8, "cac/chooseclass.lua", "ui/uieditor/menus/cac/chooseclass.lua") \
    X(9, "cac/customclass.lua", "ui/uieditor/menus/cac/customclass.lua") \
    X(10, "cac/reticleselect.lua", "ui/uieditor/menus/cac/reticleselect.lua") \
    X(11, "cac/weaponcustomizationselect.lua", "ui/uieditor/widgets/cac/customization/weaponcustomizationselect.lua") \
    X(12, "cac/weaponpreviewpane.lua", "ui/uieditor/widgets/cac/customization/weaponpreviewpane.lua") \
    X(13, "cac/chooseclass_classsettabwidget.lua", "ui/uieditor/widgets/cac/menuchooseclass/chooseclass_classsettabwidget.lua") \
    X(14, "cac/chooseclassbuttonlist.lua", "ui/uieditor/widgets/cac/menuchooseclass/chooseclassbuttonlist.lua") \
    X(15, "cac/chooseclasscpclient_ingame.lua", "ui/uieditor/widgets/cac/menuchooseclass/chooseclasscpclient_ingame.lua") \
    X(16, "cac/weaponitemmodelwidgetnew.lua", "ui/uieditor/widgets/cac/menuchooseclass/itemwidgets/weaponitemmodelwidgetnew.lua") \
    X(17, "cac/cacutility.lua", "ui_mp/t6/menus/cacutility.lua") \
    X(18, "ui/uieditor/widgets/fe_leftcontainer.lua", "ui/uieditor/widgets/footer/fe_leftcontainer.lua") \
    X(19, "ui/uieditor/menus/startmenu/startmenu_options_graphiccontent_pc.lua", "ui/uieditor/menus/startmenu/startmenu_options_graphiccontent_pc.lua")

#define LUI_EMBED(n, path, asset) EMBED_FILE(t7_lui_##n, "source/data/T7/lui/" path);
#define LUI_REPLACEMENT_EMBED(n, path, asset) EMBED_FILE(t7_lui_replacement_##n, "source/data/T7/lui/" path);

T7_LUI_FILES(LUI_EMBED)
T7_LUI_REPLACEMENTS(LUI_REPLACEMENT_EMBED)

#define LUI_ENTRY(n, path, asset) { asset, t7_lui_##n, t7_lui_##n##_end, {} },
#define LUI_REPLACEMENT_ENTRY(n, path, asset) { asset, t7_lui_replacement_##n, t7_lui_replacement_##n##_end, {} },

static lua_file_copy_t g_copies[] = {
    T7_LUI_FILES(LUI_ENTRY)
};

static lua_file_copy_t g_replacements[] = {
    T7_LUI_REPLACEMENTS(LUI_REPLACEMENT_ENTRY)
};

static constexpr int REPLACEMENT_COUNT = (int)(sizeof(g_replacements) / sizeof(g_replacements[0]));

const lua_file_t* t7_lui_pc_copy(const char* asset)
{
    return lua_file_copy_find(g_copies, (int)(sizeof(g_copies) / sizeof(g_copies[0])), asset);
}

const lua_file_t* t7_lui_pc_replacement(const char* asset)
{
    return lua_file_copy_find(g_replacements, REPLACEMENT_COUNT, asset);
}

static const char* const KEPT_FILES[] = {
    "ui/uieditor/menus/cac/attachmentcosmeticvariantselect.lua",
    "ui/uieditor/menus/cac/customclass.lua",
    "ui/uieditor/menus/cac/customization/weaponcustomization.lua",
    "ui/uieditor/menus/cac/lethalequipmentselect.lua",
    "ui/uieditor/menus/cac/overcapacity.lua",
    "ui/uieditor/menus/cac/perkselect.lua",
    "ui/uieditor/menus/cac/popups/classoptions.lua",
    "ui/uieditor/menus/cac/popups/outofunlocktokens.lua",
    "ui/uieditor/menus/cac/popups/unlockconfirmation.lua",
    "ui/uieditor/menus/cac/primaryattachmentselect.lua",
    "ui/uieditor/menus/cac/primaryopticselect.lua",
    "ui/uieditor/menus/cac/primaryweaponselect.lua",
    "ui/uieditor/menus/cac/primaryweaponvariantselect.lua",
    "ui/uieditor/menus/cac/removeitemfromclass.lua",
    "ui/uieditor/menus/cac/reticleselect.lua",
    "ui/uieditor/menus/cac/secondaryattachmentselect.lua",
    "ui/uieditor/menus/cac/secondaryopticselect.lua",
    "ui/uieditor/menus/cac/secondaryweaponselect.lua",
    "ui/uieditor/menus/cac/tacticalequipmentselect.lua",
    "ui/uieditor/menus/cac/tacticalrigselect.lua",
    "ui/uieditor/menus/cac/tacticalrigupgrade.lua",
    "ui/uieditor/menus/cac/wildcardcapacity.lua",
    "ui/uieditor/menus/cac/wildcardselect.lua",
    "ui/uieditor/menus/zm/bubblegumbuffselect.lua",
    "ui/uieditor/menus/zm/bubblegumpackedit.lua",
    "ui/uieditor/menus/zm/bubblegumpackoptions.lua",
    "ui/uieditor/menus/zm/bubblegumpacks.lua",
    "ui/uieditor/menus/zm/copybubblegumpack.lua",
    "ui/uieditor/widgets/aar/performancetab/rankiconandnumberbig.lua",
    "ui/uieditor/widgets/aar/performancetab/rankiconandnumberwidget.lua",
    "ui/uieditor/widgets/aar/performancetab/xpbar.lua",
    "ui/uieditor/widgets/aar/performancetab/xpbarcontainer.lua",
    "ui/uieditor/widgets/aar/performancetab/xpbartitleright.lua",
    "ui/uieditor/widgets/backgroundframes/backgroundpattern02.lua",
    "ui/uieditor/widgets/backgroundframes/cacbackgroundnew.lua",
    "ui/uieditor/widgets/backgroundframes/cacfullpopupbackground.lua",
    "ui/uieditor/widgets/blackmarket/bm_limiteditemribbon.lua",
    "ui/uieditor/widgets/blackmarket/cryptokeytypenameleft.lua",
    "ui/uieditor/widgets/blackmarket/cryptokeytypenameleftinternal.lua",
    "ui/uieditor/widgets/blackmarket/duplicatecounter.lua",
    "ui/uieditor/widgets/bubblegumbuffs/bubblegumbuffdescription.lua",
    "ui/uieditor/widgets/bubblegumbuffs/bubblegumbuffgumshadow.lua",
    "ui/uieditor/widgets/bubblegumbuffs/bubblegumbuffselectfootnote.lua",
    "ui/uieditor/widgets/bubblegumbuffs/bubblegumdlctextpopup.lua",
    "ui/uieditor/widgets/bubblegumbuffs/bubblegumfootnote.lua",
    "ui/uieditor/widgets/bubblegumbuffs/bubblegumgriditembutton.lua",
    "ui/uieditor/widgets/bubblegumbuffs/bubblegumpacklistitem.lua",
    "ui/uieditor/widgets/bubblegumbuffs/bubblegumpackpreview.lua",
    "ui/uieditor/widgets/bubblegumbuffs/equippedbubblegumbuffbutton.lua",
    "ui/uieditor/widgets/cac/blackmarketitemdescription.lua",
    "ui/uieditor/widgets/cac/cac_2lines.lua",
    "ui/uieditor/widgets/cac/cac_charbox.lua",
    "ui/uieditor/widgets/cac/cac_charelements.lua",
    "ui/uieditor/widgets/cac/cac_customclassdecscription.lua",
    "ui/uieditor/widgets/cac/cac_focusbarcontainer.lua",
    "ui/uieditor/widgets/cac/cac_icontokengrid.lua",
    "ui/uieditor/widgets/cac/cac_icontokeninactivexlarge.lua",
    "ui/uieditor/widgets/cac/cac_icontokenstatic.lua",
    "ui/uieditor/widgets/cac/cac_icontokenxlarge.lua",
    "ui/uieditor/widgets/cac/cac_labelnew.lua",
    "ui/uieditor/widgets/cac/cac_largeprestigestars.lua",
    "ui/uieditor/widgets/cac/cac_listbuttonlabel_right.lua",
    "ui/uieditor/widgets/cac/cac_listbuttonlabelcount.lua",
    "ui/uieditor/widgets/cac/cac_lockbig.lua",
    "ui/uieditor/widgets/cac/cac_newtag.lua",
    "ui/uieditor/widgets/cac/cac_primaryweapondescription.lua",
    "ui/uieditor/widgets/cac/cac_restriction_warning.lua",
    "ui/uieditor/widgets/cac/cac_tacticalrigdescription.lua",
    "ui/uieditor/widgets/cac/cac_wildcardwarningtext.lua",
    "ui/uieditor/widgets/cac/cac_wpnlvl.lua",
    "ui/uieditor/widgets/cac/cac_wpnlvlmeter.lua",
    "ui/uieditor/widgets/cac/customization/blackmarketclassifiedicon.lua",
    "ui/uieditor/widgets/cac/customization/challengebonusxpinfo.lua",
    "ui/uieditor/widgets/cac/customization/challengeprogressioninfo.lua",
    "ui/uieditor/widgets/cac/customization/completedrewardimage.lua",
    "ui/uieditor/widgets/cac/customization/customizationitem_nd.lua",
    "ui/uieditor/widgets/cac/customization/customizationlistbutton_nb.lua",
    "ui/uieditor/widgets/cac/customization/customizationlistbuttonimage.lua",
    "ui/uieditor/widgets/cac/customization/progressionrewardimage.lua",
    "ui/uieditor/widgets/cac/customization/weaponcustomizationselect.lua",
    "ui/uieditor/widgets/cac/customization/weaponpreviewpane.lua",
    "ui/uieditor/widgets/cac/dlclabel.lua",
    "ui/uieditor/widgets/cac/frame_labelbg.lua",
    "ui/uieditor/widgets/cac/griditembgbglow.lua",
    "ui/uieditor/widgets/cac/griditembuttonnew.lua",
    "ui/uieditor/widgets/cac/griditemupgradeiconwidget.lua",
    "ui/uieditor/widgets/cac/griditemupgradeinfo.lua",
    "ui/uieditor/widgets/cac/griditemvariantbutton.lua",
    "ui/uieditor/widgets/cac/griditemvariantrender.lua",
    "ui/uieditor/widgets/cac/menuchooseclass/categoryheader.lua",
    "ui/uieditor/widgets/cac/menuchooseclass/chooseclasswidget.lua",
    "ui/uieditor/widgets/cac/menuchooseclass/itemwidgets/cacheropreviewpanelimage.lua",
    "ui/uieditor/widgets/cac/menuchooseclass/itemwidgets/cacheropreviewpanelshader.lua",
    "ui/uieditor/widgets/cac/menuchooseclass/itemwidgets/cacheropreviewwidget.lua",
    "ui/uieditor/widgets/cac/menuchooseclass/itemwidgets/hinttextarrow.lua",
    "ui/uieditor/widgets/cac/menuchooseclass/itemwidgets/infopaneitemname.lua",
    "ui/uieditor/widgets/cac/menuchooseclass/itemwidgets/infopaneitemnamelabel.lua",
    "ui/uieditor/widgets/cac/menuchooseclass/itemwidgets/infopaneitemnamewithvariantname.lua",
    "ui/uieditor/widgets/cac/menuchooseclass/itemwidgets/infopaneitemvariantname.lua",
    "ui/uieditor/widgets/cac/menuchooseclass/itemwidgets/infopanepreviewwidget.lua",
    "ui/uieditor/widgets/cac/menuchooseclass/itemwidgets/infopaneweaponpreview.lua",
    "ui/uieditor/widgets/cac/menuchooseclass/itemwidgets/itemhinttext.lua",
    "ui/uieditor/widgets/cac/menuchooseclass/itemwidgets/perkswidget.lua",
    "ui/uieditor/widgets/cac/menuchooseclass/itemwidgets/personalizebutton.lua",
    "ui/uieditor/widgets/cac/menuchooseclass/itemwidgets/removeitembutton.lua",
    "ui/uieditor/widgets/cac/menuchooseclass/itemwidgets/weaponitemmodelwidgetnew.lua",
    "ui/uieditor/widgets/cac/menuchooseclass/itemwidgets/weaponitemmodelwidgetwildcard.lua",
    "ui/uieditor/widgets/cac/menuchooseclass/itemwidgets/weaponvariantitemhinttext.lua",
    "ui/uieditor/widgets/cac/menuchooseclass/lethalequipmentwidget.lua",
    "ui/uieditor/widgets/cac/menuchooseclass/primaryweaponattachmentswidget.lua",
    "ui/uieditor/widgets/cac/menuchooseclass/primaryweaponwidget.lua",
    "ui/uieditor/widgets/cac/menuchooseclass/secondaryweaponattachmentswidget.lua",
    "ui/uieditor/widgets/cac/menuchooseclass/secondaryweaponwidget.lua",
    "ui/uieditor/widgets/cac/menuchooseclass/specialtyperkswidget.lua",
    "ui/uieditor/widgets/cac/menuchooseclass/tacticalequipmentwidget.lua",
    "ui/uieditor/widgets/cac/menuchooseclass/tacticalrigwidget.lua",
    "ui/uieditor/widgets/cac/menuchooseclass/wildcardwidgetnew.lua",
    "ui/uieditor/widgets/cac/menuselectscreen/selectioninfowidgetnew.lua",
    "ui/uieditor/widgets/cac/menuselectscreen/selectmenuwidgetnew.lua",
    "ui/uieditor/widgets/cac/menuselectscreen/tacriginfowidget.lua",
    "ui/uieditor/widgets/cac/menuselectscreen/tacrigupgrademodelwidget.lua",
    "ui/uieditor/widgets/cac/menuselectscreen/tacrigupgradewidget.lua",
    "ui/uieditor/widgets/cac/menuselectscreen/weaponvarianticon.lua",
    "ui/uieditor/widgets/cac/menuselectscreen/wildcardinfowidget.lua",
    "ui/uieditor/widgets/cac/menuselectscreen/wildcarditembutton.lua",
    "ui/uieditor/widgets/cac/menuselectscreen/wildcarditembuttonimage.lua",
    "ui/uieditor/widgets/cac/modeiconname.lua",
    "ui/uieditor/widgets/cac/overcapacityitem.lua",
    "ui/uieditor/widgets/cac/popup_warninglabel.lua",
    "ui/uieditor/widgets/cac/purchaseinstructionwidget.lua",
    "ui/uieditor/widgets/cac/restricteditemwarning.lua",
    "ui/uieditor/widgets/cac/weaponattributes_internal.lua",
    "ui/uieditor/widgets/cac/weaponattributesbar.lua",
    "ui/uieditor/widgets/cac/weaponitemlistbuttonnew.lua",
    "ui/uieditor/widgets/cac/weaponmeterbacking.lua",
    "ui/uieditor/widgets/cpsystems/tacticalmode/griditemtacticalrig.lua",
    "ui/uieditor/widgets/cpsystems/tacticalmode/griditemupgradeicontacticalrig.lua",
    "ui/uieditor/widgets/heroes/herocustomizationoption_equippedicon.lua",
    "ui/uieditor/widgets/hud/core_ammowidget/ammowidget_backline.lua",
    "ui/uieditor/widgets/hud/cp_damagewidget/damagewidget_dot.lua",
    "ui/uieditor/widgets/hud/prematchcountdown/prematchcountdown_numbersinternal.lua",
    "ui/uieditor/widgets/lobby/common/fe_labelsubheadingb.lua",
    "ui/uieditor/widgets/lobby/common/fe_listheadersmall.lua",
    "ui/uieditor/widgets/menuspecificwidgets/scorestreaks/scorestreaksarrow.lua",
    "ui/uieditor/widgets/pregame/pregame_timer.lua",
    "ui/uieditor/widgets/pregame/pregame_timeroverlay.lua",
    "ui/uieditor/widgets/prestige/prestige_permanentunlocktokenstatic.lua",
    "ui/uieditor/widgets/prestige/prestige_permanentunlocktokenswidget.lua",
    "ui/uieditor/widgets/prestige/prestige_tokenrefundhintwidget.lua",
    "ui/uieditor/widgets/promo_ribbon.lua",
    "ui/uieditor/widgets/scorestreaks/scorestreaks_titlebox.lua",
    "ui/uieditor/widgets/scrollbars/horizontalcounterhide.lua",
    "ui/uieditor/widgets/tabbedwidgets/weapongroupstabwidget.lua",
    "ui/uieditor/widgets/zm_lockbig.lua",
    "ui/uieditor/widgets/systemoverlays/systemoverlay_classoptionsframe.lua",
    "ui/uieditor/widgets/systemoverlays/systemoverlay_layout_classoptions.lua",
    "ui/t7/utility/blackmarketutility.lua",
    "ui/uieditor/menus/charactercustomization/choosecharacterloadout.lua",
    "ui/uieditor/menus/charactercustomization/choosegender.lua",
    "ui/uieditor/menus/charactercustomization/choosehead.lua",
    "ui/uieditor/menus/charactercustomization/personalizecharacter.lua",
    "ui/uieditor/menus/cplevels/cpselectdifficulty.lua",
    "ui/uieditor/menus/mp/scorestreaks.lua",
    "ui/uieditor/widgets/blackmarket/bm_bribelabel_backing.lua",
    "ui/uieditor/widgets/blackmarket/bm_bribelabel_specialist.lua",
    "ui/uieditor/widgets/blackmarket/bm_contracts_specialist_btn_bg.lua",
    "ui/uieditor/widgets/blackmarket/bm_contracts_specialist_btn_bg_left.lua",
    "ui/uieditor/widgets/blackmarket/bm_contracts_specialiste_single_btn_bg.lua",
    "ui/uieditor/widgets/charactercustomization/choosecharacter_helpbubble.lua",
    "ui/uieditor/widgets/charactercustomization/choosecharacter_helpbubble_arrow.lua",
    "ui/uieditor/widgets/charactercustomization/choosecharacter_helpbubble_button_lbrb.lua",
    "ui/uieditor/widgets/charactercustomization/choosecharacter_helpbubble_button_pc.lua",
    "ui/uieditor/widgets/charactercustomization/choosecharacter_helpbubble_buttoncontainer.lua",
    "ui/uieditor/widgets/charactercustomization/choosecharacter_helpbubble_container.lua",
    "ui/uieditor/widgets/charactercustomization/choosecharacter_helpbubblewidget.lua",
    "ui/uieditor/widgets/charactercustomization/choosecharacter_loadoutlistitem.lua",
    "ui/uieditor/widgets/charactercustomization/choosecharacter_loadoutlistitem_mousehovericon.lua",
    "ui/uieditor/widgets/charactercustomization/choosecharacter_tabbar.lua",
    "ui/uieditor/widgets/charactercustomization/choosecharacterloadout_buttonfooter_backofcard.lua",
    "ui/uieditor/widgets/charactercustomization/choosecharacterloadout_buttonfooter_personalize.lua",
    "ui/uieditor/widgets/charactercustomization/choosecharacterloadout_cardback_bio.lua",
    "ui/uieditor/widgets/charactercustomization/choosecharacterloadoutbumper.lua",
    "ui/uieditor/widgets/charactercustomization/choosecharacterloadoutbumper_internal.lua",
    "ui/uieditor/widgets/charactercustomization/choosecharacterloadoutcarouselitem.lua",
    "ui/uieditor/widgets/charactercustomization/choosecharacterloadoutcarouselitem_back.lua",
    "ui/uieditor/widgets/charactercustomization/choosecharacterloadoutcarouselitem_backlistitem.lua",
    "ui/uieditor/widgets/charactercustomization/choosecharacterloadoutcarouselitem_infoarea.lua",
    "ui/uieditor/widgets/charactercustomization/choosecharacterloadoutcarouselitem_infoareaweapon.lua",
    "ui/uieditor/widgets/charactercustomization/choosecharacterloadoutcarouselitem_internal.lua",
    "ui/uieditor/widgets/charactercustomization/list1buttonnewstyle.lua",
    "ui/uieditor/widgets/charactercustomization/personalizecharacter_cpprogressionmessage.lua",
    "ui/uieditor/widgets/charactercustomization/personalizecharacter_listbutton.lua",
    "ui/uieditor/widgets/charactercustomization/personalizecharacter_personalizelist.lua",
    "ui/uieditor/widgets/charactercustomization/personalizedcolorslist.lua",
    "ui/uieditor/widgets/charactercustomization/personalizedcolorslistitem.lua",
    "ui/uieditor/widgets/charactercustomization/personalizehero_infoblock.lua",
    "ui/uieditor/widgets/charactercustomization/smallframewithbg.lua",
    "ui/uieditor/widgets/competitive/competitive_characterdraft_drafted.lua",
    "ui/uieditor/widgets/cplevels/cpdifficultyimagepreview.lua",
    "ui/uieditor/widgets/cplevels/cpdifficultyingamechangewarning.lua",
    "ui/uieditor/widgets/fittedtext.lua",
    "ui/uieditor/widgets/heroes/choosecharacterloadout_buttonfooter.lua",
    "ui/uieditor/widgets/heroes/choosecharacterloadout_cardback_frontofcardfooter.lua",
    "ui/uieditor/widgets/heroes/choosecharacterloadout_tabbar.lua",
    "ui/uieditor/widgets/heroes/choosecharactervignette.lua",
    "ui/uieditor/widgets/heroes/choosefaceoption.lua",
    "ui/uieditor/widgets/heroes/choosegenderbutton.lua",
    "ui/uieditor/widgets/heroes/choosegenderbutton_internal.lua",
    "ui/uieditor/widgets/heroes/herocustomizationoption.lua",
    "ui/uieditor/widgets/heroes/heroselectoptionlist.lua",
    "ui/uieditor/widgets/lobby/common/fe_guide.lua",
    "ui/uieditor/widgets/lobby/common/fe_talkerswidget.lua",
    "ui/uieditor/widgets/lobby/common/fe_talkerwidgetbase.lua",
    "ui/uieditor/widgets/lobby/common/fe_titlelinesingle.lua",
    "ui/uieditor/widgets/menuspecificwidgets/scorestreaks/equippedscorestreaksbutton.lua",
    "ui/uieditor/widgets/menuspecificwidgets/scorestreaks/equippedscorestreakslist.lua",
    "ui/uieditor/widgets/menuspecificwidgets/scorestreaks/scorestreakbutton.lua",
    "ui/uieditor/widgets/menuspecificwidgets/scorestreaks/scorestreakpreview.lua",
    "ui/uieditor/widgets/menuspecificwidgets/scorestreaks/scorestreakrequirementlabel.lua",
    "ui/uieditor/widgets/pc/choosecharacter/characterminiselector.lua",
    "ui/uieditor/widgets/pc/choosecharacter/characterminiselectoritem.lua",
    "ui/uieditor/widgets/pc/choosecharacter/characterminiselectorleftbutton.lua",
    "ui/uieditor/widgets/pc/choosecharacter/characterminiselectorrightbutton.lua",
    "ui/uieditor/widgets/pregame/pregame_draftedcontainer.lua",
    "ui/uieditor/widgets/scorestreaks/scorestreaks_banned_items.lua",
    "ui/uieditor/widgets/scorestreaks/scorestreaks_boxlabel.lua",
    "ui/uieditor/widgets/specialist/personalizespectitle.lua",
    "ui/uieditor/widgets/startgameflow/cp_confirmselection_box.lua",
    "ui/uieditor/menus/mp/scorestreakovercapacity.lua",
    "ui/uieditor/widgets/menuspecificwidgets/scorestreaks/overcapacityscorestreakbuttonnew.lua",
    "ui/uieditor/widgets/menuspecificwidgets/scorestreaks/overcapacityscorestreakinfo.lua",
    "ui/uieditor/menus/charactercustomization/chooseshowcaseweapon.lua",
    "ui/uieditor/menus/charactercustomization/choosetaunts.lua",
    "ui/uieditor/widgets/charactercustomization/chooseshowcaseweapon_listbutton.lua",
    "ui/uieditor/widgets/charactercustomization/chooseshowcaseweapon_lockedvarianttext.lua",
    "ui/uieditor/widgets/charactercustomization/chooseshowcaseweapon_selectioninfowidget.lua",
    "ui/uieditor/widgets/charactercustomization/chooseshowcaseweapon_variantbutton.lua",
    "ui/uieditor/widgets/charactercustomization/choosetaunt_tauntoptionbutton.lua",
    "ui/uieditor/widgets/charactercustomization/choosetaunts_categorylistbutton.lua",
    "ui/uieditor/widgets/charactercustomization/choosetaunts_categorylistbuttontext.lua",
    "ui/uieditor/widgets/charactercustomization/choosetaunts_gestureoptioninfo.lua",
    "ui/uieditor/widgets/charactercustomization/choosetaunts_gestureoptions.lua",
    "ui/uieditor/widgets/charactercustomization/choosetaunts_tauntcategorylist.lua",
    "ui/uieditor/widgets/charactercustomization/choosetaunts_tauntoptioninfo.lua",
    "ui/uieditor/widgets/charactercustomization/choosetaunts_tauntoptions.lua",
};

static constexpr int KEPT_COUNT = (int)(sizeof(KEPT_FILES) / sizeof(KEPT_FILES[0]));
static constexpr int KEPT_PREFETCH_PER_TICK = 4;
static constexpr uint64_t KEPT_RAWFILE_TYPE = 47;

static lua_file_t g_kept[KEPT_COUNT];
static volatile int g_kept_lock = 0;

static int kept_index(const char* asset)
{
    if (!asset)
        return -1;

    for (int i = 0; i < KEPT_COUNT; ++i)
        if (path_equals_nocase(KEPT_FILES[i], asset))
            return i;

    return -1;
}

void t7_lui_keep(const char* asset, const lua_file_t* file)
{
    const int index = kept_index(asset);

    if (index < 0 || !file || !file->buffer || file->length <= 0 || g_kept[index].buffer)
        return;

    char* const copy = (char*)codx_malloc((size_t)file->length);

    if (!copy)
    {
        log_error("lua", "Out of memory for the menu files.");
        return;
    }

    memcpy(copy, file->buffer, (size_t)file->length);

    spin_lock(&g_kept_lock);

    if (g_kept[index].buffer)
    {
        spin_unlock(&g_kept_lock);
        codx_free(copy);
        return;
    }

    g_kept[index].name = KEPT_FILES[index];
    g_kept[index].length = file->length;
    g_kept[index].reserved = 0;
    g_kept[index].buffer = copy;

    spin_unlock(&g_kept_lock);
}

struct zone_script_t
{
    uint64_t hash;
    int32_t  length;
    char*    copy;
};

static constexpr uint32_t ZONE_SCRIPTS_MAX = 4096;
static constexpr size_t ZONE_SCRIPT_BYTES_MAX = 32ull * 1024 * 1024;
static constexpr uint64_t ZONE_SCRIPT_HASH_BASIS = 0xCBF29CE484222325;
static constexpr uint64_t ZONE_SCRIPT_HASH_PRIME = 0x100000001B3;
static constexpr char LUA_EXTENSION[] = ".lua";
static constexpr size_t LUA_NAME_MAX = 256;

static zone_script_t g_zone_scripts[ZONE_SCRIPTS_MAX] = {};
static uint32_t g_zone_script_count = 0;
static size_t g_zone_script_bytes = 0;
static bool g_zone_scripts_full = false;

void t7_lui_outlive_zone(lua_file_t* file)
{
    if (!file || !readable((uintptr_t)file, sizeof(*file)) || !file->name || file->length <= 0 || !file->buffer)
        return;

    char name[LUA_NAME_MAX];

    if (!read_text(name, sizeof(name), (uintptr_t)file->name))
        return;

    const size_t extension = sizeof(LUA_EXTENSION) - 1;
    const size_t name_length = strlen(name);

    if (name_length <= extension || strcasecmp(name + name_length - extension, LUA_EXTENSION) || !readable((uintptr_t)file->buffer, (size_t)file->length))
        return;

    const size_t length = (size_t)file->length;
    const uint8_t* const bytes = (const uint8_t*)file->buffer;
    uint64_t hash = ZONE_SCRIPT_HASH_BASIS;

    for (size_t i = 0; i < length; ++i)
        hash = (hash ^ bytes[i]) * ZONE_SCRIPT_HASH_PRIME;

    uint32_t slot = (uint32_t)(hash % ZONE_SCRIPTS_MAX);

    while (g_zone_scripts[slot].copy)
    {
        if (g_zone_scripts[slot].hash == hash && g_zone_scripts[slot].length == file->length)
        {
            file->buffer = g_zone_scripts[slot].copy;
            return;
        }

        slot = (slot + 1) % ZONE_SCRIPTS_MAX;
    }

    char* const copy = g_zone_script_count + 1 < ZONE_SCRIPTS_MAX && g_zone_script_bytes + length <= ZONE_SCRIPT_BYTES_MAX ? (char*)codx_heap_alloc(length + 1) : nullptr;

    if (!copy)
    {
        if (!g_zone_scripts_full)
            log_warning("lua", "No room for more UI files of custom maps, switching maps may show a UI error.");

        g_zone_scripts_full = true;
        return;
    }

    memcpy(copy, bytes, length);
    copy[length] = 0;
    g_zone_scripts[slot] = { hash, file->length, copy };
    ++g_zone_script_count;
    g_zone_script_bytes += length;
    file->buffer = copy;
}

void t7_lui_zone_scripts_report()
{
    static uint32_t s_reported = 0;

    if (s_reported == g_zone_script_count)
        return;

    s_reported = g_zone_script_count;
    log_strict("lua", "%u UI file(s) of custom maps are kept (%zu KB)", g_zone_script_count, g_zone_script_bytes >> 10);
}

const lua_file_t* t7_lui_kept(const char* asset)
{
    const int index = kept_index(asset);

    if (index < 0 || !g_kept[index].buffer)
        return nullptr;

    return &g_kept[index];
}

static const char* const GUM_FILES[] = {
    "ui/uieditor/menus/zm/bubblegumbuffselect.lua",
    "ui/uieditor/menus/zm/bubblegumpackedit.lua",
    "ui/uieditor/menus/zm/bubblegumpackoptions.lua",
    "ui/uieditor/menus/zm/bubblegumpacks.lua",
    "ui/uieditor/menus/zm/copybubblegumpack.lua",
    "ui/uieditor/widgets/bubblegumbuffs/bubblegumbuffdescription.lua",
    "ui/uieditor/widgets/bubblegumbuffs/bubblegumbuffgumshadow.lua",
    "ui/uieditor/widgets/bubblegumbuffs/bubblegumbuffselectfootnote.lua",
    "ui/uieditor/widgets/bubblegumbuffs/bubblegumdlctextpopup.lua",
    "ui/uieditor/widgets/bubblegumbuffs/bubblegumfootnote.lua",
    "ui/uieditor/widgets/bubblegumbuffs/bubblegumgriditembutton.lua",
    "ui/uieditor/widgets/bubblegumbuffs/bubblegumpacklistitem.lua",
    "ui/uieditor/widgets/bubblegumbuffs/bubblegumpackpreview.lua",
    "ui/uieditor/widgets/bubblegumbuffs/equippedbubblegumbuffbutton.lua",
    "ui/uieditor/widgets/cac/cac_focusbarcontainer.lua",
    "ui/uieditor/widgets/cac/cac_icontokenstatic.lua",
    "ui/uieditor/widgets/cac/cac_icontokenxlarge.lua",
    "ui/uieditor/widgets/cac/cac_labelnew.lua",
    "ui/uieditor/widgets/cac/dlclabel.lua",
    "ui/uieditor/widgets/cac/griditembgbglow.lua",
    "ui/uieditor/widgets/cac/griditembuttonnew.lua",
    "ui/uieditor/widgets/cac/griditemupgradeiconwidget.lua",
    "ui/uieditor/widgets/cac/menuchooseclass/itemwidgets/hinttextarrow.lua",
    "ui/uieditor/widgets/cac/restricteditemwarning.lua",
    "ui/uieditor/widgets/hud/core_ammowidget/ammowidget_backline.lua",
    "ui/uieditor/widgets/hud/cp_damagewidget/damagewidget_dot.lua",
    "ui/uieditor/widgets/hud/prematchcountdown/prematchcountdown_numbersinternal.lua",
    "ui/uieditor/widgets/pregame/pregame_timer.lua",
    "ui/uieditor/widgets/pregame/pregame_timeroverlay.lua",
    "ui/uieditor/widgets/prestige/prestige_permanentunlocktokenstatic.lua",
    "ui/uieditor/widgets/prestige/prestige_permanentunlocktokenswidget.lua",
    "ui/uieditor/widgets/prestige/prestige_tokenrefundhintwidget.lua",
    "ui/uieditor/widgets/scorestreaks/scorestreaks_titlebox.lua",
    "ui/uieditor/widgets/tabbedwidgets/weapongroupstabwidget.lua",
    "ui/uieditor/widgets/zm_lockbig.lua",
};

void t7_lui_prefetch_kept()
{
    using find_t = uint64_t (*)(uint64_t type, const char* name, uint64_t error_if_missing, uint64_t wait);
    static int s_next = 0;
    int fetched = 0;

    for (int step = 0; step < KEPT_COUNT && fetched < KEPT_PREFETCH_PER_TICK; ++step)
    {
        const int index = (s_next + step) % KEPT_COUNT;

        if (g_kept[index].buffer)
            continue;

        ((find_t)game_offset(t7_addr::assets::DB_FindXAssetHeader))(KEPT_RAWFILE_TYPE, KEPT_FILES[index], 0, 0);
        ++fetched;
        s_next = (index + 1) % KEPT_COUNT;
    }
}

int t7_lui_kept_missing()
{
    int missing = 0;

    for (const char* const file : GUM_FILES)
    {
        const int index = kept_index(file);

        if (index < 0 || !g_kept[index].buffer)
            ++missing;
    }

    return missing;
}
