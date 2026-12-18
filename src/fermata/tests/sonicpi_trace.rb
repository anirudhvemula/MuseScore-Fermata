# SPDX-License-Identifier: GPL-3.0-only
# Run only on trusted Fermata test exports. Ruby executes each script.
# The recorder advances a separate virtual clock for each in_thread block.
require 'json'

class SonicPiTrace
  def record(path)
    @tracks = []
    code = File.read(path, encoding: 'UTF-8')
    if defined?(SonicPi::PreParser)
      code = SonicPi::PreParser.preparse(code, SonicPi::Lang::Core.vec_fns)
    end
    instance_eval(code, path)
    @tracks
  end

  def use_bpm(bpm)
    raise 'Expected seconds at 60 BPM' unless bpm == 60
  end

  def use_debug(_enabled)
  end

  def in_thread
    @tracks << []
    @time = 0
    @voice = nil
    yield
  end

  def sleep(seconds)
    raise 'Unexpected delay' unless seconds.positive?
    @time += (seconds * 1_000_000).round
  end

  def use_synth(voice)
    @voice = voice
  end

  def play(pitch, **opts)
    synth(@voice, note: pitch, **opts)
  end

  def synth(voice, note:, attack:, sustain:, release:, amp:)
    raise 'Invalid envelope' unless voice && attack.zero? && release.zero? && sustain.positive?
    @tracks.last << [@time, voice, note, (sustain * 1_000_000).round, amp]
  end

  def sample(voice, amp:)
    allowed = %i[drum_bass_hard drum_snare_hard drum_cymbal_closed drum_cymbal_open
                 drum_tom_lo_hard drum_tom_mid_hard drum_tom_hi_hard drum_cymbal_hard perc_snap perc_bell]
    raise "Unknown sample #{voice}" unless allowed.include?(voice)
    @tracks.last << [@time, voice, nil, nil, amp]
  end
end

if $PROGRAM_NAME == __FILE__
  puts JSON.generate(SonicPiTrace.new.record(ARGV.fetch(0)))
end
