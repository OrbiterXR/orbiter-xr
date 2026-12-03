-- Pandoc filter for the XRSound User Manual PDF.
-- The chapters are plain Markdown so they read well on GitHub; the print layout is defined here.

local function latex(text)
	return pandoc.RawBlock('latex', text)
end

-- GitHub ignores pandoc's {width=...} image attributes, so sized images are written as HTML <img>
function RawInline(raw)
	if raw.format == 'html' and raw.text:match('^<img%s') then
		return pandoc.utils.blocks_to_inlines(pandoc.read(raw.text, 'html').blocks)
	end
end

-- Windows paths such as $ORBITER_ROOT\Orbitersdk\XRSound\XRSound.h are wider than the text block;
-- LaTeX never breaks inside \texttt, so offer a break after each backslash
function Code(code)
	if not code.text:find('\\', 1, true) then
		return nil
	end
	local inlines = pandoc.Inlines({})
	for part in code.text:gmatch('[^\\]*\\?') do
		if part ~= '' then
			inlines:insert(pandoc.Code(part, code.attr))
			if part:sub(-1) == '\\' then
				inlines:insert(pandoc.RawInline('latex', '\\allowbreak{}'))
			end
		end
	end
	return inlines
end

local title_sizes = { '\\LARGE', '\\Large' }

-- The title page is the only <div> in the sources; the generated table of contents follows it.
-- Its headings are display text, so they are typeset by size and kept out of the table of contents.
function Div(div)
	if not div.classes:includes('title-page') then
		return nil
	end
	local content = div.content:walk({
		Header = function(header)
			return {
				latex('{' .. (title_sizes[header.level] or '\\large') .. '\\bfseries'),
				pandoc.Plain(header.content),
				latex('\\par}'),
			}
		end,
	})
	local blocks = pandoc.Blocks({ latex('\\begin{titlepage}\\centering') })
	blocks:extend(content)
	blocks:extend({
		latex('\\end{titlepage}'),
		latex('\\renewcommand{\\contentsname}{Table of Contents}\\tableofcontents'),
		latex('\\clearpage'),
	})
	return blocks
end
