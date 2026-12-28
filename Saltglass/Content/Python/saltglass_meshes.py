"""Turns the generated models into Static Mesh assets with Nanite, in /Game/Meshes.

Runs by itself when the editor opens the project and the assets are missing or older than the models.
By hand: Tools > Execute Python Script, or
	UnrealEditor-Cmd Saltglass.uproject -run=pythonscript -script=Content/Python/saltglass_meshes.py -AllowCommandletRendering
The game also runs without these assets. It then generates the models while it runs, without Nanite.
"""
import unreal


def outdated():
	return unreal.SgMeshShelf.is_outdated()


def build():
	made = unreal.SgMeshShelf.bake()
	if made < 0:
		raise RuntimeError('some models could not be baked; the lines above say which')
	unreal.log('SALTGLASS: {} models are ready for Nanite.'.format(made))


if __name__ == '__main__':
	build()
