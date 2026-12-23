-- HL2SB-style math API adapted for GabeMod Lua 5.1.
local V,A={},{}
local function make(mt,x,y,z) return setmetatable({x=x or 0,y=y or 0,z=z or 0},mt) end
function Vector(x,y,z) return make(V,x,y,z) end
function QAngle(x,y,z) return make(A,x,y,z) end
Angle=QAngle
for _,mt in ipairs({V,A}) do
    mt.__index=mt
    mt.__add=function(a,b) return make(mt,a.x+b.x,a.y+b.y,a.z+b.z) end
    mt.__sub=function(a,b) return make(mt,a.x-b.x,a.y-b.y,a.z-b.z) end
    mt.__mul=function(a,b) if type(a)=="number" then a,b=b,a end; return make(mt,a.x*b,a.y*b,a.z*b) end
    mt.__div=function(a,b) assert(b~=0,"division by zero"); return a*(1/b) end
    mt.__unm=function(a) return a*-1 end
    mt.__eq=function(a,b) return a.x==b.x and a.y==b.y and a.z==b.z end
    mt.__tostring=function(a) return string.format("%g %g %g",a.x,a.y,a.z) end
    function mt:LengthSqr() return self.x^2+self.y^2+self.z^2 end
    function mt:Length() return math.sqrt(self:LengthSqr()) end
    function mt:Init(x,y,z) self.x=x or 0; self.y=y or 0; self.z=z or 0 end
    function mt:Zero() self:Init() end
end
function V:Dot(b) return self.x*b.x+self.y*b.y+self.z*b.z end
function V:Cross(b) return Vector(self.y*b.z-self.z*b.y,self.z*b.x-self.x*b.z,self.x*b.y-self.y*b.x) end
function V:DistTo(b) return (self-b):Length() end
function V:DistToSqr(b) return (self-b):LengthSqr() end
function V:Length2D() return math.sqrt(self.x^2+self.y^2) end
function V:NormalizeInPlace() local n=self:Length(); if n>0 then self:Init(self.x/n,self.y/n,self.z/n) end; return n end
function A:Forward() local p,y=math.rad(self.x),math.rad(self.y); return Vector(math.cos(p)*math.cos(y),math.cos(p)*math.sin(y),-math.sin(p)) end
