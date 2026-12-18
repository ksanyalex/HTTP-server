dofile("benchmarks/report.lua")

local created = {}
local next_id = 0
local post_request

function setup(thread)
    next_id = next_id + 1
    thread:set("worker_id", next_id)
end

function init(args)
    math.randomseed(2000 + worker_id)

    post_request = wrk.format(
        "POST",
        "/items",
        {["Content-Type"] = "application/json"},
        '{"name":"Benchmark","value":0}'
    )
end

function request()
    local operation = math.random(1, 100)
    local id = math.random(1, 100)
    local path = "/items/" .. id

    if operation <= 50 then
        return post_request

    elseif operation <= 65 then
        return wrk.format(
            "PUT",
            path,
            {["Content-Type"] = "application/json"},
            '{"name":"Updated","value":100}'
        )

    elseif operation <= 80 then
        return wrk.format(
            "PATCH",
            path,
            {["Content-Type"] = "application/json"},
            '{"value":200}'
        )

    else
        if #created == 0 then
            return post_request
        end

        local delete_id = table.remove(created)

        return wrk.format(
            "DELETE",
            "/items/" .. delete_id
        )
    end
end

function response(status, headers, body)
    if status == 201 then
        local id = body:match('"id"%s*:%s*(%d+)')

        if id then
            created[#created + 1] = id
        end
    end
end