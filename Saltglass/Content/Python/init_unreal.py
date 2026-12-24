"""Runs when the editor opens the project: makes the materials if they are missing or out of date."""
import unreal


def _build_when_ready(_seconds):
	# Before the asset registry has seen everything, a material that exists could look missing.
	if unreal.AssetRegistryHelpers.get_asset_registry().is_loading_assets():
		return
	unreal.unregister_slate_post_tick_callback(_waiting)
	import saltglass_materials
	try:
		if saltglass_materials.outdated():
			saltglass_materials.build()
	except Exception as problem:
		unreal.log_error('SALTGLASS: the materials could not be built: {}'.format(problem))


# Commandlets (cooking, or running the script by hand) have no user interface to wait for.
if '-run=' not in unreal.SystemLibrary.get_command_line().lower():
	_waiting = unreal.register_slate_post_tick_callback(_build_when_ready)
