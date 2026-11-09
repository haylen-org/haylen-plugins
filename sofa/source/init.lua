-- Lua API of the SOFA plugin, which an app loads with `require('sofa')`. The engine part of the plugin loads the `.sofa` files of the content as the asset type `sofa.hrtfSet` on every platform, so `assets.load` reads them like any other asset, and this module gives a loaded set to the binaural voices.
local sofa = {}

-- The name of the asset type of the plugin, which `assets.load` takes for a SOFA file without the extension `.sofa`.
sofa.assetType = 'sofa.hrtfSet'

-- Gives the binaural voices that start from then on the responses of the set that the asset holds, resampled to the rate of the mixer.
function sofa.use(asset)
    if type(asset) ~= 'userdata' or asset.type ~= sofa.assetType then
        error('The function "sofa.use" takes an asset of the type "sofa.hrtfSet", such as assets.load(\'heads/listener.sofa\').', 2)
    end

    asset.value:use()
end

return sofa
