"""Runs when the editor opens the project: makes the materials and meshes that are missing or out of date."""
import unreal


def _build_when_ready(_seconds):
	# Before the asset registry has seen everything, a material that exists could look missing.
	if unreal.AssetRegistryHelpers.get_asset_registry().is_loading_assets():
		return
	unreal.unregister_slate_post_tick_callback(_waiting)
	import saltglass_materials
	import saltglass_meshes
	for what, job in (('materials', saltglass_materials), ('meshes', saltglass_meshes)):  # the meshes use the materials
		try:
			if job.outdated():
				job.build()
		except Exception as problem:
			unreal.log_error('SALTGLASS: the {} could not be built: {}'.format(what, problem))


# Commandlets (cooking, or running the script by hand) have no user interface to wait for, and the game alone has no editor.
_asked = unreal.SystemLibrary.get_command_line().lower()
if '-run=' not in _asked and '-game' not in _asked.split():
	_waiting = unreal.register_slate_post_tick_callback(_build_when_ready)
