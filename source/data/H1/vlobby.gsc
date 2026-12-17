init()
{
    level thread place_avatar();
}

place_avatar()
{
    for (;;)
    {
        wait 0.5;

        if ( !isdefined( level.camparams ) || !isdefined( level.camparams.mode ) || level.camparams.mode != "game_lobby" || isdefined( level.cac ) )
            continue;

        if ( !isdefined( level.vlplayer ) || !isdefined( level.vlavatars ) || !isdefined( level.vl_focus ) || !isdefined( level.vlavatars[level.vl_focus] ) )
            continue;

        avatar = level.vlavatars[level.vl_focus];
        camera = level.camparams.camera;

        if ( !isdefined( camera ) || !isdefined( camera.scenenode ) || abs( camera.origin[0] - avatar.origin[0] ) < 2000 )
            continue;

        avatar.lastanim = undefined;
        level.vlplayer maps\mp\_vl_avatar::playerteleportavatartoweaponroom( avatar, camera, 1 );
        wait 0.2;
        node = camera.scenenode;
        avatar setorigin( node gettagorigin( "j_prop_1" ), 1 );
        avatar scragentsynchronizeanims( 0, 0, node, "j_prop_1", "tag_origin" );
        wait 0.2;
    }
}
