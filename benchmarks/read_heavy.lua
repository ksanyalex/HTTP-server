dofile("benchmarks/report.lua")

local gets = {}
local patches = {}
local next_id = 0

function setup(thread)
    next_id = next_id + 1
    thread:set("worker_id", next_id)
end

function init(args)
    math.randomseed(1000 + worker_id)

    for i = 1, 100 do
        local path = "/items/" .. i

        gets[i] = wrk.format("GET", path)

        patches[i] = wrk.format(
            "PATCH",
            path,
            {["Content-Type"] = "application/json"},
            '{"value":100}'
        )
    end
end

function request()
    local id = math.random(1, 100)

    if math.random(1, 10) == 1 then
        return patches[id]
    end

    return gets[id]
end