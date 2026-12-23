-- The picks of the web, where the browser hands the picked files over as bytes. The plugin writes them into the folder `tmp/system-dialogs` of the storage before the promise of the pick resolves, so the app reads every file at its path as on the other platforms.
local async = require('async')
local fs = require('fs')
local log = require('log')
local storage = require('haylen.storage')

local PickedFiles = {}

local kFolder = storage.root() .. '/tmp/system-dialogs'

-- The copies of an earlier app are gone once the plugin loads again, so the folder never grows. The writes of a pick wait for it, and a folder that cannot be emptied keeps its old files, which the log names.
local function clearFolder()
    if not fs.exists(kFolder) then
        return nil
    end
    local removal = fs.removeRecursive(kFolder)
    return removal:catch(function(message)
        log.warn('The copies of picked files in "' .. kFolder .. '" could not be removed: ' .. tostring(message))
    end)
end

local clearing = clearFolder()

local nextPick = 1

local function checked(promise)
    local _, message = promise:await()
    if message then
        error(message, 0)
    end
end

-- Each pick writes into a numbered folder of its own, and a second file of the same name goes into a numbered folder inside it.
local function writeTree(place, picked)
    local root
    local directories = {}
    local used = {}

    for _, file in ipairs(picked) do
        local name = file.name
        local first, parent = name:match('^([^/]+)/(.+)/[^/]+$')
        if not first then
            first = name:match('^([^/]+)/[^/]+$')
        end
        if not first or (root and root ~= first) or name:find('[%z\\]') or name:find('//', 1, true) or used[name] then
            error('The selected folder contains an invalid or duplicate file name.', 0)
        end

        for part in name:gmatch('[^/]+') do
            if part == '.' or part == '..' then
                error('The selected folder contains an invalid path.', 0)
            end
        end

        root = first
        used[name] = true
        local directory = place .. '/' .. first
        if parent then
            directory = directory .. '/' .. parent
        end
        if not directories[directory] then
            checked(fs.mkdir(directory))
            directories[directory] = true
        end

        checked(fs.writeFile(place .. '/' .. name, file.data))
    end

    if not root then
        error('The browser returned an empty folder.', 0)
    end

    return place .. '/' .. root
end

local function write(picked, tree)
    if clearing then
        clearing:await()
    end
    local folder = kFolder .. '/' .. nextPick
    nextPick = nextPick + 1

    if tree then
        return writeTree(folder, picked)
    end

    local used = {}
    local files = {}
    for index, file in ipairs(picked) do
        local place = folder
        if used[file.name] then
            place = folder .. '/' .. index
        end
        used[file.name] = true
        checked(fs.mkdir(place))
        local path = place .. '/' .. file.name
        checked(fs.writeFile(path, file.data))
        files[index] = {name = file.name, path = path}
    end
    return files
end

-- Returns a promise that awaits the promise of the picker and resolves with the paths of the copies of its files, or of its folder when `tree` is true, or with `nil` when the person cancelled. It fails with the failure of the picker, or with the code `failed` when the files cannot be written.
function PickedFiles.write(picker, tree)
    return async.promise(function()
        local picked, _, failure = picker:await()
        if failure then
            error(failure, 0)
        end
        if picked == nil then
            return nil
        end

        local ok, files = pcall(write, picked, tree)
        if not ok then
            error({code = 'failed', message = 'The picked files could not be written for the app: ' .. tostring(files)}, 0)
        end
        return files
    end)
end

return PickedFiles
