#using scripts\shared\callbacks_shared;
#using scripts\shared\system_shared;

#namespace codx_bgb;

function autoexec __init__sytem__()
{
	system::register("codx_bgb", &__init__, undefined, undefined);
}

function __init__()
{
	callback::on_connect(&on_player_connect);
}

function on_player_connect()
{
	self endon("disconnect");

	for (;;)
	{
		self waittill("menuresponse", menu, response);

		if (!isdefined(response))
			continue;

		if (response == "codx_bgb_hello")
		{
			self iprintln("codx_bgb_ready");
			continue;
		}

		tokens = strtok(response, ",");

		if (tokens.size != 6 || tokens[0] != "codx_bgb")
			continue;

		self apply_pack(tokens);
	}
}

function apply_pack(tokens)
{
	if (!isdefined(level.bgb) || !isdefined(self.bgb_pack))
		return;

	names = [];
	quantities = [];

	for (i = 1; i < tokens.size; i++)
	{
		parts = strtok(tokens[i], ":");
		name = parts[0];

		if (!isdefined(level.bgb[name]))
			return;

		names[names.size] = name;
		quantities[quantities.size] = (parts.size > 1 ? int(parts[1]) : -1);
	}

	self.bgb_pack = names;
	self.bgb_pack_randomized = [];

	if (!isdefined(self.bgb_stats))
		self.bgb_stats = [];

	for (i = 0; i < names.size; i++)
	{
		name = names[i];

		if (!(isdefined(level.bgb[name].consumable) && level.bgb[name].consumable) || isdefined(self.bgb_stats[name]))
			continue;

		self.bgb_stats[name] = spawnstruct();
		self.bgb_stats[name].var_e0b06b47 = (quantities[i] >= 0 ? quantities[i] : self getbgbremaining(name));
		self.bgb_stats[name].bgb_used_this_game = 0;
	}
}
